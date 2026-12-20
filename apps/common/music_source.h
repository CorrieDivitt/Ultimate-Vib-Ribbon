#pragma once
// Inside vib_music: one decoder per kind of file, each giving 16-bit PCM in small
// pieces, so a song is never held in memory more than once (as the 44.1 kHz
// result). music_file.cpp picks one by the file's extension.

#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

namespace vibr {

class MusicSource {
 public:
  virtual ~MusicSource() = default;
  // Up to `max_frames` frames, interleaved, `channels` samples each; 0 at the end.
  // Throws std::runtime_error if the file turns out to be damaged.
  virtual std::uint64_t read(std::int16_t* out, std::uint64_t max_frames) = 0;
  // The total in frames at `rate`, without decoding where the file says it
  // (0 when it does not).
  virtual std::uint64_t frames() = 0;

  unsigned rate = 0;
  unsigned channels = 0;
};

// The path as std::filesystem wants it (UTF-8 in, any characters on Windows).
inline std::filesystem::path fs_path(const std::string& utf8_path) {
  return std::filesystem::path(std::u8string(utf8_path.begin(), utf8_path.end()));
}

// Apple Lossless in an MP4 file (.m4a), music_alac.cpp. Throws NotAlac for an .m4a
// whose sound is something else (AAC), for open_aac to try.
struct NotAlac : std::runtime_error {
  using std::runtime_error::runtime_error;
};
std::unique_ptr<MusicSource> open_alac(const std::string& utf8_path);
// AAC (.m4a, .aac) through the system's decoder, music_aac.cpp: Windows and Android
// only (aac_supported()); elsewhere it throws.
bool aac_supported();
std::unique_ptr<MusicSource> open_aac(const std::string& utf8_path);
// Ogg Vorbis and Ogg Opus (.ogg, .oga, .opus; the codec from the file), music_ogg.cpp.
std::unique_ptr<MusicSource> open_ogg(const std::string& utf8_path);
// DSD: Sony's .dsf and Philips' .dff (DSDIFF, not DST-compressed), music_dsd.cpp.
// Read at 44.1 or 48 kHz (DSD rates are multiples of 64 times one of them).
std::unique_ptr<MusicSource> open_dsd(const std::string& utf8_path);

}  // namespace vibr
