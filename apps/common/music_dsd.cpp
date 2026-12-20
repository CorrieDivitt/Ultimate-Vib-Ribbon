// DSD (Super Audio CD's 1-bit sound): Sony's .dsf and Philips' .dff (DSDIFF), our own
// reader and our own DSD-to-PCM filters.
//
// A DSD stream is 64 times 44.1 kHz (DSD64, 2.8224 MHz) or a multiple (DSD128, 256,
// 512), or the same over 48 kHz. Its noise is pushed above about 25 kHz and is loud
// there, so the conversion must remove nearly all of it before lowering the rate.
// Three steps, each a linear-phase low-pass filter keeping one output in N:
//   1. the 1-bit stream to 4 x the base rate (176.4 kHz), a 192-tap filter per 64 x
//      (24 bytes of bits per output; each byte's eight taps are summed through a table,
//      so a sample costs 24 additions), stopping 120 dB of noise from 145 kHz up;
//   2. to 2 x (88.2 kHz), a 31-tap half-band filter (zero every other tap);
//   3. to the base rate (44.1 kHz), a 139-tap half-band filter: flat to 20 kHz, 100 dB
//      down from 24.1 kHz, so nothing folds back below 20 kHz.
// Every filter is a Kaiser-windowed sinc made when a file is opened. Together they
// delay the sound by about 1 ms, the same in what the game plays and what it analyses.
// Level: SACD's reference level is half the 1-bit range, which here becomes full
// scale (+6 dB); the rare louder peaks are clipped. Only the first two channels of a
// surround file are decoded (the game plays the front left and right).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>

#include "music_source.h"

namespace vibr {
namespace {

constexpr double kPi = 3.14159265358979323846;

double bessel_i0(double x) {
  double sum = 1, term = 1;
  for (int k = 1; k < 64; ++k) {
    term *= (x / (2 * k)) * (x / (2 * k));
    sum += term;
    if (term < sum * 1e-17) break;
  }
  return sum;
}

// A low-pass filter of `taps` (cutoff in cycles per input sample), Kaiser-windowed,
// scaled to pass DC unchanged.
std::vector<double> low_pass(int taps, double cutoff, double beta) {
  std::vector<double> h(static_cast<std::size_t>(taps));
  const double middle = (taps - 1) / 2.0, i0b = bessel_i0(beta);
  double sum = 0;
  for (int n = 0; n < taps; ++n) {
    const double x = n - middle, r = x / middle;
    const double sinc = x == 0 ? 2 * cutoff : std::sin(2 * kPi * cutoff * x) / (kPi * x);
    h[std::size_t(n)] = sinc * bessel_i0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / i0b;
    sum += h[std::size_t(n)];
  }
  for (double& v : h) v /= sum;
  return h;
}

// Step 1: bytes of bits (first in time in the top bit) to one output every
// `step` bytes, from the last `bytes` of them.
class BitFilter {
 public:
  BitFilter(int bytes, int step) : bytes_(bytes), step_(step), table_(std::size_t(bytes) * 256) {
    const std::vector<double> h = low_pass(bytes * 8, 1.0 / (32.0 * step / 2), 12.0);  // (cutoff 2 x base)
    for (int k = 0; k < bytes; ++k)
      for (int b = 0; b < 256; ++b) {
        double s = 0;
        for (int t = 0; t < 8; ++t) s += h[std::size_t(k * 8 + t)] * ((b >> (7 - t)) & 1 ? 1.0 : -1.0);
        table_[std::size_t(k) * 256 + std::size_t(b)] = float(s);
      }
  }

  struct State {
    std::vector<unsigned char> hist;  // the window twice over, so it is always in one piece
    int at = 0, count = 0;
  };
  State start() const { return {std::vector<unsigned char>(std::size_t(bytes_) * 2, 0x69), 0, 0}; }  // (0x69: DSD silence)

  // Pushes one byte; true with an output in `out` every step bytes.
  bool push(State& s, unsigned char byte, float& out) const {
    s.hist[std::size_t(s.at)] = s.hist[std::size_t(s.at + bytes_)] = byte;
    s.at = s.at + 1 == bytes_ ? 0 : s.at + 1;
    if (++s.count < step_) return false;
    s.count = 0;
    const unsigned char* w = s.hist.data() + s.at;  // oldest first
    const float* t = table_.data();
    float a = 0, b = 0, c = 0, d = 0;  // (four sums at once: bytes_ is a multiple of 4)
    for (int k = 0; k < bytes_; k += 4, t += 1024) {
      a += t[w[k]];
      b += t[256 + w[k + 1]];
      c += t[512 + w[k + 2]];
      d += t[768 + w[k + 3]];
    }
    out = (a + b) + (c + d);
    return true;
  }

 private:
  int bytes_, step_;
  std::vector<float> table_;
};

// Steps 2 and 3: a half-band filter keeping every second output. Its length is 4L + 3:
// apart from the middle tap, only every second one is not zero, and the two halves
// are mirror images, so each output costs L + 2 multiplications.
class HalfBand {
 public:
  HalfBand(int taps, double beta) : taps_(taps) {
    const std::vector<double> h = low_pass(taps, 0.25, beta);
    for (int n = 0; n < (taps - 1) / 2; n += 2) pairs_.push_back(float(h[std::size_t(n)]));
    middle_ = float(h[std::size_t((taps - 1) / 2)]);
  }

  struct State {
    std::vector<float> hist;
    int at = 0;
    bool odd = false;
  };
  State start() const { return {std::vector<float>(std::size_t(taps_) * 2, 0.0f), 0, false}; }

  bool push(State& s, float x, float& out) const {
    s.hist[std::size_t(s.at)] = s.hist[std::size_t(s.at + taps_)] = x;
    s.at = s.at + 1 == taps_ ? 0 : s.at + 1;
    s.odd = !s.odd;
    if (s.odd) return false;
    const float* w = s.hist.data() + s.at;
    const float* e = w + taps_ - 1;
    const std::size_t n = pairs_.size();
    float a = 0, b = 0;
    std::size_t i = 0;
    for (; i + 1 < n; i += 2) {
      a += pairs_[i] * (w[2 * i] + e[-std::ptrdiff_t(2 * i)]);
      b += pairs_[i + 1] * (w[2 * i + 2] + e[-std::ptrdiff_t(2 * i + 2)]);
    }
    if (i < n) a += pairs_[i] * (w[2 * i] + e[-std::ptrdiff_t(2 * i)]);
    out = a + b + middle_ * w[(taps_ - 1) / 2];
    return true;
  }

 private:
  int taps_;
  std::vector<float> pairs_;
  float middle_ = 0;
};

std::uint32_t le32(const unsigned char* p) { return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 | std::uint32_t(p[3]) << 24; }
std::uint64_t le64(const unsigned char* p) { return le32(p) | std::uint64_t(le32(p + 4)) << 32; }
std::uint32_t be32(const unsigned char* p) { return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3]; }
std::uint64_t be64(const unsigned char* p) { return std::uint64_t(be32(p)) << 32 | be32(p + 4); }
bool is(const unsigned char* p, const char* id) { return std::memcmp(p, id, 4) == 0; }

class DsdSource final : public MusicSource {
 public:
  explicit DsdSource(const std::string& path) : path_(path), in_(fs_path(path), std::ios::binary) {
    if (!in_) throw std::runtime_error("cannot open " + path);
    unsigned char head[4];
    if (!in_.read(reinterpret_cast<char*>(head), 4)) fail();
    if (is(head, "DSD ")) read_dsf();
    else if (is(head, "FRM8")) read_dff();
    else fail();
    if (file_channels_ == 0 || file_channels_ > 32 || fs_ == 0 || fs_ % 64 != 0) fail();
    unsigned base = 0, m = 0;
    for (const unsigned b : {44100u, 48000u})
      if (fs_ % (64 * b) == 0) base = b, m = fs_ / (64 * b);
    if (!base || m > 16) throw std::runtime_error("a DSD rate the game does not read (" + std::to_string(fs_) + " Hz): " + path);
    rate = base;
    channels = std::min(file_channels_, 2u);
    step_ = int(2 * m);
    total_ = bits_ / (64 * std::uint64_t(m));
    bit_ = std::make_unique<BitFilter>(24 * int(m), step_);
    for (unsigned c = 0; c < channels; ++c) {
      s1_.push_back(bit_->start());
      s2_.push_back(half2_.start());
      s3_.push_back(half3_.start());
    }
    bytes_left_ = bits_ / 8;
    in_.clear();
    in_.seekg(std::streamoff(data_at_));
  }

  std::uint64_t frames() override { return total_; }

  std::uint64_t read(std::int16_t* out, std::uint64_t max) override {
    std::uint64_t done = 0;
    while (done < max && given_ < total_) {
      if (used_ == pending_.size() / channels) {
        pending_.clear();
        used_ = 0;
        if (!fill()) {  // (a file cut short: silence to its stated length)
          const std::uint64_t n = std::min(max - done, total_ - given_);
          std::fill_n(out + done * channels, std::size_t(n * channels), std::int16_t(0));
          done += n;
          given_ += n;
          continue;
        }
        continue;
      }
      const std::uint64_t n = std::min({max - done, std::uint64_t(pending_.size() / channels - used_), total_ - given_});
      std::copy_n(pending_.data() + used_ * channels, std::size_t(n * channels), out + done * channels);
      used_ += std::size_t(n);
      done += n;
      given_ += n;
    }
    return done;
  }

 private:
  [[noreturn]] void fail() const { throw std::runtime_error("not a readable DSD file: " + path_); }

  void get(unsigned char* p, std::size_t n) {
    if (!in_.read(reinterpret_cast<char*>(p), std::streamsize(n))) fail();
  }

  // Sony's DSF: little-endian chunks "DSD " (28 bytes), "fmt ", "data"; each channel's
  // bits in blocks (4096 bytes) taking turns, first in time in the lowest bit.
  void read_dsf() {
    unsigned char h[24];
    get(h, 24);
    std::uint64_t at = le64(h);  // (the "DSD " chunk's size)
    in_.seekg(std::streamoff(at));
    unsigned char f[12];
    get(f, 12);
    if (!is(f, "fmt ")) fail();
    const std::uint64_t fmt_size = le64(f + 4);
    unsigned char b[40];
    get(b, 40);
    if (le32(b + 4) != 0) throw std::runtime_error("a compressed DSF file, which the game does not read: " + path_);
    file_channels_ = le32(b + 12);
    fs_ = le32(b + 16);
    lsb_first_ = le32(b + 20) == 1;
    bits_ = le64(b + 24);
    block_ = le32(b + 32);
    if (block_ == 0 || block_ > 1 << 20) fail();
    at += fmt_size;
    in_.seekg(std::streamoff(at));
    get(f, 12);
    if (!is(f, "data")) fail();
    data_at_ = at + 12;
    dsf_ = true;
  }

  // Philips' DSDIFF: big-endian chunks with 64-bit sizes inside "FRM8"/"DSD "; the
  // sound in a "DSD " chunk, one byte of each channel in turn, first in time in the top bit.
  void read_dff() {
    unsigned char h[12];
    get(h, 12);
    if (!is(h + 8, "DSD ")) fail();
    const std::uint64_t end = 12 + be64(h);
    std::uint64_t at = 16;
    while (at + 12 <= end) {
      in_.clear();
      in_.seekg(std::streamoff(at));
      unsigned char c[12];
      get(c, 12);
      const std::uint64_t size = be64(c + 4), body = at + 12;
      if (is(c, "PROP")) {
        std::uint64_t p = body + 4;  // (after "SND ")
        while (p + 12 <= body + size) {
          in_.seekg(std::streamoff(p));
          unsigned char s[12];
          get(s, 12);
          const std::uint64_t sub = be64(s + 4);
          unsigned char v[4];
          if (is(s, "FS  ")) {
            get(v, 4);
            fs_ = be32(v);
          } else if (is(s, "CHNL")) {
            get(v, 2);
            file_channels_ = unsigned(v[0]) << 8 | v[1];
          } else if (is(s, "CMPR")) {
            get(v, 4);
            if (!is(v, "DSD ")) throw std::runtime_error("a DST-compressed DSDIFF file, which the game does not read: " + path_);
          }
          p += 12 + sub + (sub & 1);
        }
      } else if (is(c, "DSD ")) {
        data_at_ = body;
        data_size_ = size;
      } else if (is(c, "DST ")) {
        throw std::runtime_error("a DST-compressed DSDIFF file, which the game does not read: " + path_);
      }
      at = body + size + (size & 1);
    }
    if (!data_at_ || !file_channels_) fail();
    bits_ = data_size_ / file_channels_ * 8;
  }

  // Reads and filters the next piece of the file; false at its end.
  bool fill() {
    if (bytes_left_ == 0) return false;
    std::vector<std::vector<unsigned char>> bytes(channels);
    if (dsf_) {
      raw_.resize(std::size_t(block_) * file_channels_);
      if (!in_.read(reinterpret_cast<char*>(raw_.data()), std::streamsize(raw_.size()))) {
        bytes_left_ = 0;
        return false;
      }
      const std::size_t n = std::size_t(std::min<std::uint64_t>(block_, bytes_left_));
      for (unsigned c = 0; c < channels; ++c) bytes[c].assign(raw_.data() + std::size_t(c) * block_, raw_.data() + std::size_t(c) * block_ + n);
      bytes_left_ -= n;
      if (lsb_first_)
        for (auto& ch : bytes)
          for (unsigned char& b : ch) b = reverse(b);
    } else {
      const std::size_t n = std::size_t(std::min<std::uint64_t>(4096, bytes_left_));
      raw_.resize(n * file_channels_);
      if (!in_.read(reinterpret_cast<char*>(raw_.data()), std::streamsize(raw_.size()))) {
        bytes_left_ = 0;
        return false;
      }
      for (unsigned c = 0; c < channels; ++c) {
        bytes[c].resize(n);
        for (std::size_t k = 0; k < n; ++k) bytes[c][k] = raw_[k * file_channels_ + c];
      }
      bytes_left_ -= n;
    }
    // Every channel the same number of bytes, so the same number of outputs.
    std::vector<std::vector<float>> outs(channels);
    for (unsigned c = 0; c < channels; ++c)
      for (const unsigned char b : bytes[c]) {
        float x, y, z;
        if (bit_->push(s1_[c], b, x) && half2_.push(s2_[c], x, y) && half3_.push(s3_[c], y, z)) outs[c].push_back(z);
      }
    for (std::size_t k = 0; k < outs[0].size(); ++k)
      for (unsigned c = 0; c < channels; ++c) {
        const float v = std::nearbyint(outs[c][k] * 2.0f * 32767.0f);  // (+6 dB, see the top)
        pending_.push_back(std::int16_t(std::clamp(v, -32768.0f, 32767.0f)));
      }
    return true;
  }

  static unsigned char reverse(unsigned char b) {
    static const auto table = [] {
      std::array<unsigned char, 256> t{};
      for (int v = 0; v < 256; ++v) {
        int r = 0;
        for (int k = 0; k < 8; ++k) r |= ((v >> k) & 1) << (7 - k);
        t[std::size_t(v)] = static_cast<unsigned char>(r);
      }
      return t;
    }();
    return table[b];
  }

  std::string path_;
  std::ifstream in_;
  bool dsf_ = false, lsb_first_ = false;
  unsigned file_channels_ = 0, fs_ = 0, block_ = 0;
  std::uint64_t bits_ = 0, data_at_ = 0, data_size_ = 0, bytes_left_ = 0, total_ = 0, given_ = 0;
  int step_ = 0;
  std::unique_ptr<BitFilter> bit_;
  HalfBand half2_{31, 10.0}, half3_{139, 10.0};
  std::vector<BitFilter::State> s1_;
  std::vector<HalfBand::State> s2_, s3_;
  std::vector<unsigned char> raw_;
  std::vector<std::int16_t> pending_;
  std::size_t used_ = 0;
};

}  // namespace

std::unique_ptr<MusicSource> open_dsd(const std::string& utf8_path) { return std::make_unique<DsdSource>(utf8_path); }

}  // namespace vibr
