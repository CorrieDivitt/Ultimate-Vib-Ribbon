// AAC (.m4a, .aac): through the system's own decoder, since AAC decoders that may be
// shipped freely are rare. Windows: Media Foundation. Android: the NDK's MediaExtractor
// and MediaCodec. Elsewhere (Linux, the Steam Frame's native build) AAC is not read.
//
// The two systems may handle the encoder's run-up at the start differently, so the same
// AAC file can give a course a few milliseconds apart on Windows and on Android; the
// length is the file's own (its duration) on both.

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "music_source.h"

#if defined(_WIN32)
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#elif defined(__ANDROID__)
#include <fcntl.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaFormat.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace vibr {
namespace {

// What the decoders share: decoded frames waiting to be read, and the length.
class PendingSource : public MusicSource {
 public:
  std::uint64_t frames() override { return total_; }
  std::uint64_t read(std::int16_t* out, std::uint64_t max) override {
    std::uint64_t done = 0;
    while (done < max) {
      if (used_ * channels >= pending_.size()) {
        pending_.clear();
        used_ = 0;
        if (ended_ || !decode_more()) break;
        continue;
      }
      const std::uint64_t n = std::min<std::uint64_t>(max - done, pending_.size() / channels - used_);
      std::copy_n(pending_.data() + used_ * channels, std::size_t(n * channels), out + done * channels);
      used_ += std::size_t(n);
      done += n;
    }
    return done;
  }

 protected:
  // Adds decoded samples to pending_; false at the end.
  virtual bool decode_more() = 0;
  // Decodes until the format is known (the container's can differ from the decoder's,
  // as with HE-AAC), keeping what came out.
  void prime(const std::string& path) {
    while (pending_.empty() && !ended_)
      if (!decode_more()) ended_ = true;
    if (channels == 0 || rate == 0) throw std::runtime_error("not a readable AAC file: " + path);
  }
  void set_length_us(double microseconds) { total_ = microseconds > 0 ? std::uint64_t(microseconds * rate / 1e6 + 0.5) : 0; }

  std::vector<std::int16_t> pending_;
  std::size_t used_ = 0;
  bool ended_ = false;
  std::uint64_t total_ = 0;
};

#if defined(_WIN32)

template <class T>
struct Com {
  T* p = nullptr;
  Com() = default;
  Com(const Com&) = delete;
  Com& operator=(const Com&) = delete;
  ~Com() { reset(); }
  void reset() {
    if (p) p->Release();
    p = nullptr;
  }
  T** put() {
    reset();
    return &p;
  }
  T* operator->() const { return p; }
};

class MfSource final : public PendingSource {
 public:
  explicit MfSource(const std::string& path) : path_(path) {
    try {
      open();
    } catch (...) {
      release();  // (no destructor runs for a constructor that throws)
      throw;
    }
  }
  ~MfSource() override { release(); }

 private:
  void open() {
    const std::string& path = path_;
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    com_ = SUCCEEDED(co);  // (another mode already set on this thread is fine too)
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE)))
      throw std::runtime_error("AAC needs Windows' Media Foundation (on Windows N: the Media Feature Pack): " + path);
    mf_ = true;
    const DWORD audio = DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    Com<IMFMediaType> want;
    if (FAILED(MFCreateSourceReaderFromURL(fs_path(path).wstring().c_str(), nullptr, reader_.put())) ||
        FAILED(reader_->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS), FALSE)) ||
        FAILED(reader_->SetStreamSelection(audio, TRUE)) || FAILED(MFCreateMediaType(want.put())) ||
        FAILED(want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) || FAILED(want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM)) ||
        FAILED(want->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16)) || FAILED(reader_->SetCurrentMediaType(audio, nullptr, want.p)))
      throw std::runtime_error("not a readable AAC file: " + path);
    read_format();
    PROPVARIANT d;
    PropVariantInit(&d);
    double us = 0;
    if (SUCCEEDED(reader_->GetPresentationAttribute(DWORD(MF_SOURCE_READER_MEDIASOURCE), MF_PD_DURATION, &d)) && d.vt == VT_UI8)
      us = double(d.uhVal.QuadPart) / 10.0;  // (in 100 ns)
    PropVariantClear(&d);
    prime(path);
    set_length_us(us);
  }
  void release() {
    reader_.reset();
    if (mf_) MFShutdown();
    if (com_) CoUninitialize();
    mf_ = com_ = false;
  }

  void read_format() {
    Com<IMFMediaType> got;
    UINT32 ch = 0, hz = 0, bits = 0;
    if (FAILED(reader_->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), got.put())) ||
        FAILED(got->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch)) || FAILED(got->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &hz)) ||
        FAILED(got->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bits)) || bits != 16 || ch == 0 || hz == 0)
      throw std::runtime_error("not a readable AAC file: " + path_);
    if (produced_ && (channels != ch || rate != hz)) throw std::runtime_error("an AAC file whose format changes partway: " + path_);
    channels = ch;
    rate = hz;
  }

  bool decode_more() override {
    for (;;) {
      DWORD flags = 0;
      Com<IMFSample> sample;
      if (FAILED(reader_->ReadSample(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0, nullptr, &flags, nullptr, sample.put())))
        throw std::runtime_error("not a readable AAC file: " + path_);
      if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) read_format();
      if (sample.p) {
        Com<IMFMediaBuffer> buffer;
        BYTE* data = nullptr;
        DWORD bytes = 0;
        if (SUCCEEDED(sample->ConvertToContiguousBuffer(buffer.put())) && SUCCEEDED(buffer->Lock(&data, nullptr, &bytes))) {
          const auto* s = reinterpret_cast<const std::int16_t*>(data);
          pending_.insert(pending_.end(), s, s + bytes / 2);
          buffer->Unlock();
          produced_ = produced_ || bytes > 0;
        }
      }
      if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
        ended_ = true;
        return !pending_.empty();
      }
      if (!pending_.empty()) return true;
    }
  }

  std::string path_;
  bool com_ = false, mf_ = false, produced_ = false;
  Com<IMFSourceReader> reader_;
};

#elif defined(__ANDROID__)

class NdkSource final : public PendingSource {
 public:
  explicit NdkSource(const std::string& path) : path_(path) {
    try {
      start();
    } catch (...) {
      release();  // (no destructor runs for a constructor that throws)
      throw;
    }
  }
  ~NdkSource() override { release(); }

 private:
  void start() {
    const std::string& path = path_;
    fd_ = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    struct stat st {};
    if (fd_ < 0 || fstat(fd_, &st) != 0) throw std::runtime_error("cannot open " + path);
    ex_ = AMediaExtractor_new();
    if (!ex_ || AMediaExtractor_setDataSourceFd(ex_, fd_, 0, st.st_size) != AMEDIA_OK) fail();
    const std::size_t tracks = AMediaExtractor_getTrackCount(ex_);
    double us = 0;
    for (std::size_t t = 0; t < tracks && !codec_; ++t) {
      AMediaFormat* format = AMediaExtractor_getTrackFormat(ex_, t);
      const char* mime = nullptr;
      if (format && AMediaFormat_getString(format, AMEDIAFORMAT_KEY_MIME, &mime) && mime && std::strncmp(mime, "audio/", 6) == 0 &&
          AMediaExtractor_selectTrack(ex_, t) == AMEDIA_OK) {
        codec_ = AMediaCodec_createDecoderByType(mime);
        if (!codec_ || AMediaCodec_configure(codec_, format, nullptr, nullptr, 0) != AMEDIA_OK || AMediaCodec_start(codec_) != AMEDIA_OK) {
          AMediaFormat_delete(format);
          fail();
        }
        started_ = true;
        std::int64_t duration = 0;
        if (AMediaFormat_getInt64(format, AMEDIAFORMAT_KEY_DURATION, &duration)) us = double(duration);
        read_format(format);  // (the container's view; the decoder's replaces it)
      }
      if (format) AMediaFormat_delete(format);
    }
    if (!codec_) fail();
    prime(path);
    set_length_us(us);
  }
  void release() {
    if (codec_) {
      if (started_) AMediaCodec_stop(codec_);
      AMediaCodec_delete(codec_);
    }
    if (ex_) AMediaExtractor_delete(ex_);
    if (fd_ >= 0) close(fd_);
    codec_ = nullptr, ex_ = nullptr, fd_ = -1, started_ = false;
  }

  [[noreturn]] void fail() const { throw std::runtime_error("not a readable AAC file: " + path_); }

  void read_format(AMediaFormat* format) {
    std::int32_t ch = 0, hz = 0, encoding = 2;
    if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &ch) && ch > 0) channels = unsigned(ch);
    if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_SAMPLE_RATE, &hz) && hz > 0) rate = unsigned(hz);
    if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_PCM_ENCODING, &encoding)) float_ = encoding == 4;  // (2: 16-bit, 4: float)
  }

  bool decode_more() override {
    for (int idle = 0; idle < 400;) {  // (about 4 s with nothing coming out: give up)
      if (!input_done_) {
        const ssize_t in = AMediaCodec_dequeueInputBuffer(codec_, 0);
        if (in >= 0) {
          std::size_t room = 0;
          std::uint8_t* buf = AMediaCodec_getInputBuffer(codec_, std::size_t(in), &room);
          const ssize_t n = buf ? AMediaExtractor_readSampleData(ex_, buf, room) : -1;
          if (n < 0) {
            AMediaCodec_queueInputBuffer(codec_, std::size_t(in), 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
            input_done_ = true;
          } else {
            const std::int64_t when = AMediaExtractor_getSampleTime(ex_);
            AMediaCodec_queueInputBuffer(codec_, std::size_t(in), 0, std::size_t(n), std::uint64_t(std::max<std::int64_t>(when, 0)), 0);
            AMediaExtractor_advance(ex_);
          }
        }
      }
      AMediaCodecBufferInfo info{};
      const ssize_t out = AMediaCodec_dequeueOutputBuffer(codec_, &info, 10000);
      if (out >= 0) {
        std::size_t size = 0;
        const std::uint8_t* data = AMediaCodec_getOutputBuffer(codec_, std::size_t(out), &size);
        if (data && info.size > 0 && std::size_t(info.offset) + std::size_t(info.size) <= size) {
          const std::uint8_t* p = data + info.offset;
          if (float_) {
            for (std::size_t k = 0; k + 4 <= std::size_t(info.size); k += 4) {
              float f;
              std::memcpy(&f, p + k, 4);
              pending_.push_back(std::int16_t(std::clamp(f * 32768.0f, -32768.0f, 32767.0f)));
            }
          } else {
            const auto* s = reinterpret_cast<const std::int16_t*>(p);
            pending_.insert(pending_.end(), s, s + info.size / 2);
          }
        }
        AMediaCodec_releaseOutputBuffer(codec_, std::size_t(out), false);
        if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) {
          ended_ = true;
          return !pending_.empty();
        }
        if (!pending_.empty()) return true;
        idle = 0;
      } else if (out == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
        AMediaFormat* format = AMediaCodec_getOutputFormat(codec_);
        if (format) {
          const unsigned before_ch = channels, before_hz = rate;
          read_format(format);
          AMediaFormat_delete(format);
          if (got_output_ && (channels != before_ch || rate != before_hz)) throw std::runtime_error("an AAC file whose format changes partway: " + path_);
        }
      } else {
        ++idle;
      }
      got_output_ = got_output_ || !pending_.empty();
    }
    fail();
  }

  std::string path_;
  int fd_ = -1;
  AMediaExtractor* ex_ = nullptr;
  AMediaCodec* codec_ = nullptr;
  bool started_ = false, input_done_ = false, float_ = false, got_output_ = false;
};

#endif

}  // namespace

bool aac_supported() {
#if defined(_WIN32) || defined(__ANDROID__)
  return true;
#else
  return false;
#endif
}

std::unique_ptr<MusicSource> open_aac(const std::string& utf8_path) {
#if defined(_WIN32)
  return std::make_unique<MfSource>(utf8_path);
#elif defined(__ANDROID__)
  return std::make_unique<NdkSource>(utf8_path);
#else
  throw std::runtime_error("AAC files are read on Windows and Android only: " + utf8_path);
#endif
}

}  // namespace vibr
