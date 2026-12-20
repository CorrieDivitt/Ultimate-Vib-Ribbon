// Ogg files: Vorbis (.ogg, .oga) through stb_vorbis (Sean Barrett, public domain or
// MIT), and Opus (.opus, or Opus inside a .ogg) through libopus (Xiph, BSD) with our
// own reader of Ogg pages and Opus's header. A file's first stream is read; a second
// one chained after it is not.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <vector>

#include "music_source.h"
#include "opus_multistream.h"

// stb_vorbis's declarations (its code is compiled in stb_vorbis.c, beside this file).
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

namespace vibr {
namespace {

std::FILE* open_c_file(const std::string& path) {
#ifdef _WIN32
  return _wfopen(fs_path(path).wstring().c_str(), L"rb");  // (any characters in the name)
#else
  return std::fopen(path.c_str(), "rb");
#endif
}

// ---------------------------------------------------------------- Vorbis

class VorbisSource final : public MusicSource {
 public:
  explicit VorbisSource(const std::string& path) {
    std::FILE* f = open_c_file(path);
    if (!f) throw std::runtime_error("cannot open " + path);
    int error = 0;
    v_ = stb_vorbis_open_file(f, 1, &error, nullptr);  // (closes the file when done)
    if (!v_) throw std::runtime_error("not a readable Ogg Vorbis file: " + path);  // (stb closed the file)
    const stb_vorbis_info info = stb_vorbis_get_info(v_);
    rate = info.sample_rate;
    channels = unsigned(std::max(info.channels, 0));
  }
  ~VorbisSource() override { stb_vorbis_close(v_); }
  std::uint64_t frames() override { return stb_vorbis_stream_length_in_samples(v_); }
  std::uint64_t read(std::int16_t* out, std::uint64_t max) override {
    const auto n = stb_vorbis_get_samples_short_interleaved(v_, int(channels), out, int(std::min<std::uint64_t>(max, 1 << 16) * channels));
    return n > 0 ? std::uint64_t(n) : 0;
  }

 private:
  stb_vorbis* v_ = nullptr;
};

// ---------------------------------------------------------------- Ogg pages

std::uint32_t le32(const unsigned char* p) { return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 | std::uint32_t(p[3]) << 24; }
std::uint64_t le64(const unsigned char* p) { return le32(p) | std::uint64_t(le32(p + 4)) << 32; }

// The packets of the file's first stream, in order.
class OggPackets {
 public:
  OggPackets(const std::string& path) : path_(path), in_(fs_path(path), std::ios::binary) {
    if (!in_) throw std::runtime_error("cannot open " + path);
  }

  // The next whole packet; false at the end of the stream.
  bool next(std::vector<unsigned char>& packet) {
    packet.clear();
    for (;;) {
      if (seg_ == segs_.size() && !page()) return false;
      while (seg_ < segs_.size()) {
        const unsigned n = segs_[seg_++];
        packet.insert(packet.end(), body_.begin() + std::ptrdiff_t(at_), body_.begin() + std::ptrdiff_t(at_ + n));
        at_ += n;
        if (n < 255) return true;  // (a segment under 255 bytes ends a packet)
      }
    }
  }

  // The last granule position of the stream (its length in samples), found from the
  // end of the file; -1 if none.
  std::int64_t last_granule() {
    in_.clear();
    in_.seekg(0, std::ios::end);
    const std::int64_t size = std::int64_t(in_.tellg());
    for (std::int64_t back = 65536; ; back *= 4) {
      const std::int64_t from = std::max<std::int64_t>(0, size - back);
      std::vector<unsigned char> tail(std::size_t(size - from));
      in_.clear();
      in_.seekg(std::streamoff(from));
      in_.read(reinterpret_cast<char*>(tail.data()), std::streamsize(tail.size()));
      std::int64_t found = -1;
      for (std::size_t k = 0; k + 27 <= tail.size(); ++k)
        if (std::memcmp(tail.data() + k, "OggS", 4) == 0 && le32(tail.data() + k + 14) == serial_) {
          const std::int64_t g = std::int64_t(le64(tail.data() + k + 6));
          if (g != -1) found = g;
        }
      if (found >= 0 || from == 0) return found;
    }
  }

  [[noreturn]] void fail(const char* kind) const { throw std::runtime_error(std::string("not a readable ") + kind + " file: " + path_); }

 private:
  bool page() {
    for (;;) {
      unsigned char h[27];
      if (!in_.read(reinterpret_cast<char*>(h), 27)) return false;
      if (std::memcmp(h, "OggS", 4) != 0) return false;
      const std::uint32_t serial = le32(h + 14);
      if (!have_serial_) serial_ = serial, have_serial_ = true;
      segs_.resize(h[26]);
      if (!in_.read(reinterpret_cast<char*>(segs_.data()), std::streamsize(segs_.size()))) return false;
      std::size_t body = 0;
      for (const unsigned char s : segs_) body += s;
      body_.resize(body);
      if (!in_.read(reinterpret_cast<char*>(body_.data()), std::streamsize(body))) return false;
      if (serial != serial_) continue;  // (another stream's page)
      if ((h[5] & 4) && body == 0) return false;
      seg_ = 0, at_ = 0;
      return true;
    }
  }

  std::string path_;
  std::ifstream in_;
  std::vector<unsigned char> segs_, body_;
  std::size_t seg_ = 0, at_ = 0;
  std::uint32_t serial_ = 0;
  bool have_serial_ = false;
};

// ---------------------------------------------------------------- Opus

// Opus is always decoded at 48 kHz. Its header says how many samples at the start
// are the encoder's run-up (pre-skip, dropped here) and a gain to apply; the last
// page's granule position says where the sound ends.
class OpusSource final : public MusicSource {
 public:
  explicit OpusSource(const std::string& path) : ogg_(path) {
    std::vector<unsigned char> head;
    if (!ogg_.next(head) || head.size() < 19 || std::memcmp(head.data(), "OpusHead", 8) != 0) ogg_.fail("Opus");
    const unsigned file_channels = head[9];
    skip_ = unsigned(head[10] | head[11] << 8);
    const auto gain = std::int16_t(std::uint16_t(head[16] | head[17] << 8));
    const int family = head[18];
    int streams = 1, coupled = file_channels > 1 ? 1 : 0;
    unsigned char mapping[255] = {0, 1};
    if (family == 0) {
      if (file_channels < 1 || file_channels > 2) ogg_.fail("Opus");
    } else {
      if (head.size() < 21 + std::size_t(file_channels) || file_channels == 0) ogg_.fail("Opus");
      streams = head[19];
      coupled = head[20];
      std::memcpy(mapping, head.data() + 21, file_channels);
    }
    int error = 0;
    dec_.reset(opus_multistream_decoder_create(48000, int(file_channels), streams, coupled, mapping, &error));
    if (!dec_ || error != OPUS_OK) ogg_.fail("Opus");
    opus_multistream_decoder_ctl(dec_.get(), OPUS_SET_GAIN(gain));
    std::vector<unsigned char> tags;
    if (!ogg_.next(tags) || tags.size() < 8 || std::memcmp(tags.data(), "OpusTags", 8) != 0) ogg_.fail("Opus");
    const std::int64_t end = ogg_.last_granule();
    total_ = end > std::int64_t(skip_) ? std::uint64_t(end - skip_) : 0;
    rate = 48000;
    channels = file_channels;
    // (Back to the first sound packet: last_granule() moved the file.)
    ogg_ = OggPackets(path);
    std::vector<unsigned char> skip;
    ogg_.next(skip), ogg_.next(skip);
    pcm_.resize(5760 * std::size_t(channels));  // (120 ms, the longest packet)
  }
  std::uint64_t frames() override { return total_; }

  std::uint64_t read(std::int16_t* out, std::uint64_t max) override {
    std::uint64_t done = 0;
    while (done < max) {
      if (used_ == ready_) {
        if (!ogg_.next(packet_)) break;
        const int n = opus_multistream_decode(dec_.get(), packet_.data(), opus_int32(packet_.size()), pcm_.data(), 5760, 0);
        if (n < 0) continue;  // (a damaged packet: left out)
        ready_ = unsigned(n), used_ = 0;
        const unsigned drop = std::min(skip_, ready_);  // (the run-up)
        skip_ -= drop, used_ += drop;
        continue;
      }
      const std::uint64_t n = std::min<std::uint64_t>(max - done, ready_ - used_);
      std::copy_n(pcm_.data() + std::size_t(used_) * channels, std::size_t(n * channels), out + done * channels);
      used_ += unsigned(n);
      done += n;
    }
    return done;
  }

 private:
  OggPackets ogg_;
  struct Free {
    void operator()(OpusMSDecoder* d) const { opus_multistream_decoder_destroy(d); }
  };
  std::unique_ptr<OpusMSDecoder, Free> dec_;
  std::vector<unsigned char> packet_;
  std::vector<opus_int16> pcm_;
  unsigned skip_ = 0, ready_ = 0, used_ = 0;
  std::uint64_t total_ = 0;
};

}  // namespace

std::unique_ptr<MusicSource> open_ogg(const std::string& utf8_path) {
  // Which codec: the first packet says ("OpusHead", or "\x01vorbis").
  OggPackets ogg(utf8_path);
  std::vector<unsigned char> first;
  if (!ogg.next(first)) ogg.fail("Ogg");
  if (first.size() >= 8 && std::memcmp(first.data(), "OpusHead", 8) == 0) return std::make_unique<OpusSource>(utf8_path);
  if (first.size() >= 7 && std::memcmp(first.data(), "\x01vorbis", 7) == 0) return std::make_unique<VorbisSource>(utf8_path);
  throw std::runtime_error("an Ogg file with neither Vorbis nor Opus in it: " + utf8_path);
}

}  // namespace vibr
