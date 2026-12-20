// Apple Lossless (ALAC) in an MP4 file (.m4a): our own small reader for the file's
// boxes (where each packet is), and Apple's open-source decoder for the packets
// (github.com/macosforge/alac, Apache 2.0, built in vib_alac without our warnings).

#include <algorithm>
#include <cstring>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <vector>

#include "ALACBitUtilities.h"
#include "ALACDecoder.h"
#include "music_source.h"

namespace vibr {
namespace {

std::uint32_t be32(const unsigned char* p) { return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3]; }
std::uint64_t be64(const unsigned char* p) { return std::uint64_t(be32(p)) << 32 | be32(p + 4); }
std::uint32_t tag(const char* s) { return be32(reinterpret_cast<const unsigned char*>(s)); }

struct Box {
  std::uint32_t type = 0;
  std::uint64_t body = 0, end = 0;  // file offsets: after the header, past the box
};

class Mp4 {
 public:
  Mp4(const std::string& path) : path_(path), in_(fs_path(path), std::ios::binary) {
    if (!in_) throw std::runtime_error("cannot open " + path);
    in_.seekg(0, std::ios::end);
    size_ = std::uint64_t(in_.tellg());
  }

  std::vector<unsigned char> bytes(std::uint64_t at, std::uint64_t n) {
    if (at > size_ || n > size_ - at) fail();
    std::vector<unsigned char> b(static_cast<std::size_t>(n));
    in_.clear();
    in_.seekg(std::streamoff(at));
    if (n && !in_.read(reinterpret_cast<char*>(b.data()), std::streamsize(n))) fail();
    return b;
  }

  // The boxes directly inside [from, to).
  std::vector<Box> children(std::uint64_t from, std::uint64_t to) {
    std::vector<Box> boxes;
    for (std::uint64_t at = from; to >= 8 && at <= to - 8;) {
      const std::vector<unsigned char> h = bytes(at, 8);
      std::uint64_t box_size = be32(h.data()), header = 8;
      if (box_size == 1) {
        box_size = be64(bytes(at + 8, 8).data());
        header = 16;
      } else if (box_size == 0) {
        box_size = to - at;  // (to the end)
      }
      if (box_size < header || box_size > to - at) fail();
      boxes.push_back({be32(h.data() + 4), at + header, at + box_size});
      at += box_size;
    }
    return boxes;
  }

  static std::optional<Box> find(const std::vector<Box>& boxes, const char* type) {
    for (const Box& b : boxes)
      if (b.type == tag(type)) return b;
    return std::nullopt;
  }

  [[noreturn]] void fail() const { throw std::runtime_error("not a readable Apple Lossless (.m4a) file: " + path_); }

  std::uint64_t size() const { return size_; }

 private:
  std::string path_;
  std::ifstream in_;
  std::uint64_t size_ = 0;
};

class AlacSource final : public MusicSource {
 public:
  explicit AlacSource(const std::string& path) : mp4_(path) {
    const std::optional<Box> moov = Mp4::find(mp4_.children(0, mp4_.size()), "moov");
    if (!moov) mp4_.fail();
    bool other_codec = false;
    for (const Box& trak : mp4_.children(moov->body, moov->end)) {
      if (trak.type != tag("trak")) continue;
      const std::vector<Box> in_trak = mp4_.children(trak.body, trak.end);
      const std::optional<Box> mdia = Mp4::find(in_trak, "mdia");
      if (!mdia) continue;
      const std::vector<Box> in_mdia = mp4_.children(mdia->body, mdia->end);
      const std::optional<Box> hdlr = Mp4::find(in_mdia, "hdlr");
      const std::optional<Box> mdhd = Mp4::find(in_mdia, "mdhd");
      const std::optional<Box> minf = Mp4::find(in_mdia, "minf");
      if (!hdlr || !minf || be32(mp4_.bytes(hdlr->body + 8, 4).data()) != tag("soun")) continue;
      const std::optional<Box> stbl = Mp4::find(mp4_.children(minf->body, minf->end), "stbl");
      if (!stbl) continue;
      const std::vector<Box> tables = mp4_.children(stbl->body, stbl->end);
      const std::optional<Box> stsd = Mp4::find(tables, "stsd");
      if (!stsd) continue;
      // The first sample description: an 'alac' entry holds an 'alac' box with the
      // decoder's settings (the "magic cookie"); 'mp4a' is AAC.
      const std::vector<Box> entries = mp4_.children(stsd->body + 8, stsd->end);
      if (entries.empty()) continue;
      if (entries[0].type != tag("alac")) {
        other_codec = true;
        continue;
      }
      // (The audio entry: 8 bytes, then 20 of sound description version 0; version 1
      // adds 16 bytes, version 2 adds 36.)
      const std::uint64_t sound = entries[0].body + 8;
      const std::vector<unsigned char> v = mp4_.bytes(sound, 2);
      const std::uint32_t version = std::uint32_t(v[0]) << 8 | v[1];
      const std::uint64_t inner = sound + 20 + (version == 1 ? 16 : version == 2 ? 36 : 0);
      const std::optional<Box> cookie = Mp4::find(mp4_.children(inner, entries[0].end), "alac");
      if (!cookie) mp4_.fail();
      std::vector<unsigned char> magic = mp4_.bytes(cookie->body - 8, cookie->end - cookie->body + 8);  // (with its box header)
      if (decoder_.Init(magic.data(), std::uint32_t(magic.size())) != 0) mp4_.fail();
      read_packets(tables);
      // Length: the media header's duration (in the sample rate, as iTunes writes it),
      // else every packet full.
      const ALACSpecificConfig& c = decoder_.mConfig;
      total_ = std::uint64_t(packets_.size()) * c.frameLength;
      if (mdhd) {
        const std::vector<unsigned char> h = mp4_.bytes(mdhd->body, 32);
        const bool v1 = h[0] == 1;
        const std::uint32_t scale = be32(h.data() + (v1 ? 20 : 12));
        const std::uint64_t duration = v1 ? be64(h.data() + 24) : be32(h.data() + 16);
        if (scale) total_ = std::min(total_, std::uint64_t(double(duration) * c.sampleRate / scale + 0.5));
      }
      rate = c.sampleRate;
      channels = c.numChannels;
      if (c.numChannels == 0 || c.numChannels > 8 || c.frameLength == 0 || c.frameLength > 1 << 16 ||
          (c.bitDepth != 16 && c.bitDepth != 20 && c.bitDepth != 24 && c.bitDepth != 32))
        mp4_.fail();
      decoded_.resize(std::size_t(c.frameLength) * c.numChannels * 4);
      return;
    }
    if (other_codec) throw NotAlac("not Apple Lossless (AAC?): " + path);
    mp4_.fail();
  }

  std::uint64_t frames() override { return total_; }

  std::uint64_t read(std::int16_t* out, std::uint64_t max) override {
    std::uint64_t done = 0;
    while (done < max && given_ < total_) {
      std::uint64_t n = std::min(max - done, total_ - given_);
      if (used_ == ready_) {
        if (next_ < packets_.size()) {
          decode_packet(packets_[next_++]);
          continue;
        }
        // Past the last packet: silence up to the header's length.
        std::fill_n(out + done * channels, std::size_t(n * channels), std::int16_t(0));
      } else {
        n = std::min(n, std::uint64_t(ready_ - used_));
        std::copy_n(decoded16_.data() + std::size_t(used_) * channels, std::size_t(n * channels), out + done * channels);
        used_ += std::uint32_t(n);
      }
      done += n;
      given_ += n;
    }
    return done;
  }

 private:
  struct Packet {
    std::uint64_t at;
    std::uint32_t size;
  };

  void read_packets(const std::vector<Box>& tables) {
    const std::optional<Box> stsz = Mp4::find(tables, "stsz");
    const std::optional<Box> stsc = Mp4::find(tables, "stsc");
    const std::optional<Box> stco = Mp4::find(tables, "stco");
    const std::optional<Box> co64 = Mp4::find(tables, "co64");
    if (!stsz || !stsc || (!stco && !co64)) mp4_.fail();
    // Sizes.
    std::vector<unsigned char> b = mp4_.bytes(stsz->body, stsz->end - stsz->body);
    if (b.size() < 12) mp4_.fail();
    const std::uint32_t same = be32(b.data() + 4), count = be32(b.data() + 8);
    if (!same && b.size() < 12 + std::uint64_t(count) * 4) mp4_.fail();
    std::vector<std::uint32_t> sizes(count);
    for (std::uint32_t k = 0; k < count; ++k) sizes[k] = same ? same : be32(b.data() + 12 + std::size_t(k) * 4);
    // Chunk offsets.
    const Box co = co64 ? *co64 : *stco;
    b = mp4_.bytes(co.body, co.end - co.body);
    if (b.size() < 8) mp4_.fail();
    const std::uint32_t chunks = be32(b.data() + 4);
    const std::size_t width = co64 ? 8 : 4;
    if (b.size() < 8 + std::uint64_t(chunks) * width) mp4_.fail();
    std::vector<std::uint64_t> offsets(chunks);
    for (std::uint32_t k = 0; k < chunks; ++k) offsets[k] = co64 ? be64(b.data() + 8 + k * width) : be32(b.data() + 8 + k * width);
    // Packets per chunk: runs of (first chunk, packets in each).
    b = mp4_.bytes(stsc->body, stsc->end - stsc->body);
    if (b.size() < 8) mp4_.fail();
    const std::uint32_t runs = be32(b.data() + 4);
    if (b.size() < 8 + std::uint64_t(runs) * 12) mp4_.fail();
    std::uint32_t sample = 0;
    for (std::uint32_t r = 0; r < runs && sample < count; ++r) {
      const std::uint32_t first = be32(b.data() + 8 + r * 12), per = be32(b.data() + 12 + r * 12);
      const std::uint32_t last = r + 1 < runs ? be32(b.data() + 8 + (r + 1) * 12) : chunks + 1;  // (1-based, exclusive)
      if (first == 0 || last < first) mp4_.fail();
      for (std::uint32_t chunk = first; chunk < last && chunk <= chunks && sample < count; ++chunk) {
        std::uint64_t at = offsets[chunk - 1];
        for (std::uint32_t k = 0; k < per && sample < count; ++k, ++sample) {
          packets_.push_back({at, sizes[sample]});
          at += sizes[sample];
        }
      }
    }
    if (packets_.empty()) mp4_.fail();
  }

  void decode_packet(const Packet& p) {
    const ALACSpecificConfig& c = decoder_.mConfig;
    if (p.size > c.maxFrameBytes + 64 && c.maxFrameBytes != 0) mp4_.fail();
    packet_ = mp4_.bytes(p.at, p.size);
    packet_.resize(packet_.size() + 64, 0);  // (room should a damaged packet read past its end)
    BitBuffer bits;
    BitBufferInit(&bits, packet_.data(), p.size);
    std::uint32_t got = 0;
    if (decoder_.Decode(&bits, decoded_.data(), c.frameLength, c.numChannels, &got) != 0 || got > c.frameLength) mp4_.fail();
    // To 16 bits: the top 16 of 20 and 24-bit samples (3 bytes each, little-endian;
    // 20-bit ones lie in the top of 24), of 32-bit ones.
    const std::size_t n = std::size_t(got) * c.numChannels;
    decoded16_.resize(std::max(decoded16_.size(), std::size_t(c.frameLength) * c.numChannels));
    for (std::size_t k = 0; k < n; ++k) {
      std::int16_t v;
      switch (c.bitDepth) {
        case 16: std::memcpy(&v, decoded_.data() + k * 2, 2); break;
        case 20:
        case 24: v = std::int16_t(std::uint16_t(decoded_[k * 3 + 1] | decoded_[k * 3 + 2] << 8)); break;
        default: {
          std::int32_t w;
          std::memcpy(&w, decoded_.data() + k * 4, 4);
          v = std::int16_t(w >> 16);
        }
      }
      decoded16_[k] = v;
    }
    ready_ = got;
    used_ = 0;
  }

  Mp4 mp4_;
  ALACDecoder decoder_;
  std::vector<Packet> packets_;
  std::vector<unsigned char> packet_, decoded_;
  std::vector<std::int16_t> decoded16_;
  std::size_t next_ = 0;
  std::uint32_t ready_ = 0, used_ = 0;
  std::uint64_t total_ = 0, given_ = 0;
};

}  // namespace

std::unique_ptr<MusicSource> open_alac(const std::string& utf8_path) { return std::make_unique<AlacSource>(utf8_path); }

}  // namespace vibr
