#include "music_file.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "dr_flac.h"  // (implementations compiled in decoders.cpp)
#include "dr_mp3.h"
#include "dr_wav.h"
#include "music_source.h"

namespace vibr {
namespace {

std::string lower_extension(const std::string& utf8_path) {
  const std::u8string u = fs_path(utf8_path).extension().u8string();  // (not string(): Windows' code page)
  std::string ext(u.begin(), u.end());
  std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return ext;
}

// A file name as the C libraries want it: wide on Windows, so any characters open.
#ifdef _WIN32
std::wstring native_name(const std::string& utf8_path) { return fs_path(utf8_path).wstring(); }
#endif

// The frame count CdWriter gives for `frames` at `rate`.
std::uint64_t cd_frames(std::uint64_t frames, unsigned rate) {
  if (rate == 44100 || rate == 0 || frames == 0) return frames;
  return static_cast<std::uint64_t>(double(frames) * 44100.0 / rate);
}

constexpr std::uint64_t kShortest = 44100 * 10;  // a course needs 10 s at least

// To 44.1 kHz stereo as the frames come: mono doubled, extra channels dropped, other
// rates by linear interpolation. The same numbers as the whole-song conversion of
// 1.3.0 and before (so a song keeps its course), without holding the song twice.
class CdWriter {
 public:
  CdWriter(unsigned rate, unsigned channels, std::uint64_t expected_frames)
      : rate_(rate == 0 ? 44100 : rate), channels_(std::max(1u, channels)) {
    if (expected_frames) out_.reserve(std::size_t(cd_frames(expected_frames, rate_)) * 2);
  }

  void push(const std::int16_t* in, std::uint64_t frames) {
    for (std::uint64_t f = 0; f < frames; ++f) {
      const std::int16_t* p = in + f * channels_;
      const std::array<std::int16_t, 2> frame{p[0], channels_ > 1 ? p[1] : p[0]};
      if (rate_ == 44100) {
        out_.push_back(frame[0]);
        out_.push_back(frame[1]);
      } else {
        prev_ = cur_;
        cur_ = frame;
        // Every output whose two neighbours (input frames i and i + 1) are both here.
        for (;; ++o_) {
          const double at = double(o_) * rate_ / 44100.0;
          const auto i = static_cast<std::uint64_t>(at);
          if (i + 1 > in_) break;  // (in_ is the newest frame's index)
          emit(at, i, prev_, cur_);
        }
      }
      ++in_;
    }
  }

  std::vector<std::int16_t> finish() {
    if (rate_ != 44100 && in_ > 0) {
      const std::uint64_t total = cd_frames(in_, rate_);
      out_.resize(std::size_t(std::min<std::uint64_t>(total, o_)) * 2);
      // The last outputs lean on the last frame only (its neighbour is past the end).
      for (; o_ < total; ++o_) {
        const double at = double(o_) * rate_ / 44100.0;
        emit(at, std::min<std::uint64_t>(static_cast<std::uint64_t>(at), in_ - 1), cur_, cur_);
      }
    }
    return std::move(out_);
  }

 private:
  void emit(double at, std::uint64_t i, const std::array<std::int16_t, 2>& a, const std::array<std::int16_t, 2>& b) {
    const double t = at - double(i);
    for (int c = 0; c < 2; ++c) out_.push_back(static_cast<std::int16_t>(std::lround((1 - t) * a[std::size_t(c)] + t * b[std::size_t(c)])));
  }

  unsigned rate_, channels_;
  std::uint64_t in_ = 0, o_ = 0;
  std::array<std::int16_t, 2> prev_{}, cur_{};
  std::vector<std::int16_t> out_;
};

// ---------------------------------------------------------------- dr_libs sources

class Mp3Source final : public MusicSource {
 public:
  explicit Mp3Source(const std::string& path) {
#ifdef _WIN32
    const bool ok = drmp3_init_file_w(&mp3_, native_name(path).c_str(), nullptr);
#else
    const bool ok = drmp3_init_file(&mp3_, path.c_str(), nullptr);
#endif
    if (!ok) throw std::runtime_error("not a readable MP3: " + path);
    rate = mp3_.sampleRate;
    channels = mp3_.channels;
  }
  ~Mp3Source() override { drmp3_uninit(&mp3_); }
  std::uint64_t read(std::int16_t* out, std::uint64_t max) override { return drmp3_read_pcm_frames_s16(&mp3_, max, out); }
  std::uint64_t frames() override { return drmp3_get_pcm_frame_count(&mp3_); }  // (its frames counted)

 private:
  drmp3 mp3_{};
};

class FlacSource final : public MusicSource {
 public:
  explicit FlacSource(const std::string& path) {
#ifdef _WIN32
    flac_ = drflac_open_file_w(native_name(path).c_str(), nullptr);
#else
    flac_ = drflac_open_file(path.c_str(), nullptr);
#endif
    if (!flac_) throw std::runtime_error("not a readable FLAC: " + path);
    rate = flac_->sampleRate;
    channels = flac_->channels;
  }
  ~FlacSource() override { drflac_close(flac_); }
  std::uint64_t read(std::int16_t* out, std::uint64_t max) override { return drflac_read_pcm_frames_s16(flac_, max, out); }
  std::uint64_t frames() override { return flac_->totalPCMFrameCount; }

 private:
  drflac* flac_ = nullptr;
};

// WAV (also RF64 and Wave64) and AIFF/AIFC: PCM of any size, float, A-law, mu-law,
// and WAV's ADPCM; dr_wav makes 16-bit of each.
class WavSource final : public MusicSource {
 public:
  WavSource(const std::string& path, const char* kind) {
#ifdef _WIN32
    const bool ok = drwav_init_file_w(&wav_, native_name(path).c_str(), nullptr);
#else
    const bool ok = drwav_init_file(&wav_, path.c_str(), nullptr);
#endif
    if (!ok) throw std::runtime_error(std::string("not a readable ") + kind + ": " + path);
    rate = wav_.sampleRate;
    channels = wav_.channels;
  }
  ~WavSource() override { drwav_uninit(&wav_); }
  std::uint64_t read(std::int16_t* out, std::uint64_t max) override { return drwav_read_pcm_frames_s16(&wav_, max, out); }
  std::uint64_t frames() override { return wav_.totalPCMFrameCount; }

 private:
  drwav wav_{};
};

std::unique_ptr<MusicSource> open_source(const std::string& path) {
  const std::string ext = lower_extension(path);
  std::unique_ptr<MusicSource> s;
  if (ext == ".mp3") s = std::make_unique<Mp3Source>(path);
  else if (ext == ".flac") s = std::make_unique<FlacSource>(path);
  else if (ext == ".wav" || ext == ".wave" || ext == ".w64" || ext == ".rf64") s = std::make_unique<WavSource>(path, "WAV");
  else if (ext == ".aif" || ext == ".aiff" || ext == ".aifc") s = std::make_unique<WavSource>(path, "AIFF");
  else if (ext == ".m4a") {
    try {
      s = open_alac(path);
    } catch (const NotAlac&) {
      s = open_aac(path);  // (most .m4a files: AAC)
    }
  } else if (ext == ".aac") s = open_aac(path);
  else if (ext == ".ogg" || ext == ".oga" || ext == ".opus") s = open_ogg(path);
  else if (ext == ".dsf" || ext == ".dff") s = open_dsd(path);
  else throw std::runtime_error("not a kind of music file the game reads: " + path);
  if (s->channels == 0) throw std::runtime_error("no sound channels in " + path);
  return s;
}

constexpr std::uint64_t kPiece = 4096;  // frames decoded at a time

}  // namespace

bool is_music_extension(const std::string& utf8_path) {
  static const char* const kKinds[] = {".mp3", ".flac", ".wav", ".wave", ".w64", ".rf64", ".aif", ".aiff", ".aifc",
                                       ".m4a", ".dsf", ".dff", ".ogg", ".oga", ".opus"};
  const std::string ext = lower_extension(utf8_path);
  if (ext == ".aac") return aac_supported();
  return std::any_of(std::begin(kKinds), std::end(kKinds), [&](const char* k) { return ext == k; });
}

std::uint64_t probe_music_frames(const std::string& utf8_path) {
  const std::unique_ptr<MusicSource> s = open_source(utf8_path);
  std::uint64_t frames = s->frames();
  if (frames == 0) return std::uint64_t(load_music(utf8_path).pcm.size() / 2);  // (a stream that does not say)
  frames = cd_frames(frames, s->rate);
  if (frames < kShortest) throw std::runtime_error("too short to make a course from (under 10 seconds): " + utf8_path);
  return frames;
}

Music load_music(const std::string& utf8_path) {
  const std::unique_ptr<MusicSource> s = open_source(utf8_path);
  Music m;
  m.source_rate = s->rate;
  m.source_channels = s->channels;
  // Every kind but MP3 says its length in the header (an MP3's would need a count
  // first). Where it does, the song is exactly that long, cut or ended with silence,
  // so it always matches probe_music_frames() and the CD's table of contents.
  const std::uint64_t length = lower_extension(utf8_path) != ".mp3" ? s->frames() : 0;
  CdWriter writer(s->rate, s->channels, length);
  std::vector<std::int16_t> piece(std::size_t(kPiece) * s->channels);
  std::uint64_t got = 0;
  while (length == 0 || got < length) {
    const std::uint64_t n = s->read(piece.data(), length ? std::min(kPiece, length - got) : kPiece);
    if (n == 0) break;
    writer.push(piece.data(), n);
    got += n;
  }
  if (length > got) {
    std::fill(piece.begin(), piece.end(), std::int16_t(0));
    for (; got < length; got += std::min(kPiece, length - got)) writer.push(piece.data(), std::min(kPiece, length - got));
  }
  m.pcm = writer.finish();
  if (m.pcm.size() < kShortest * 2) throw std::runtime_error("too short to make a course from (under 10 seconds): " + utf8_path);
  return m;
}

}  // namespace vibr
