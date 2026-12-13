#include "recorder/writer/wav_file_writer.h"

#include <cstdint>
#include <cstring>
#include <filesystem>

#include "bridge/audio_endpoint_catalog.h"

namespace xue_hua_audio_windows {

WavFileWriter::WavFileWriter(const std::string& path, int sample_rate,
                             int channels)
    : file_(std::filesystem::path(AudioEndpointCatalog::Utf8ToWide(path)),
            std::ios::binary | std::ios::trunc) {
  if (!file_.is_open()) {
    return;
  }
  const uint32_t byte_rate = static_cast<uint32_t>(sample_rate * channels * 2);
  const uint16_t block_align = static_cast<uint16_t>(channels * 2);
  uint8_t header[44] = {};
  std::memcpy(header, "RIFF\0\0\0\0WAVEfmt ", 16);
  const uint32_t fmt_size = 16;
  const uint16_t pcm = 1;
  const uint16_t channels16 = static_cast<uint16_t>(channels);
  const uint32_t rate32 = static_cast<uint32_t>(sample_rate);
  const uint16_t bits = 16;
  std::memcpy(header + 16, &fmt_size, 4);
  std::memcpy(header + 20, &pcm, 2);
  std::memcpy(header + 22, &channels16, 2);
  std::memcpy(header + 24, &rate32, 4);
  std::memcpy(header + 28, &byte_rate, 4);
  std::memcpy(header + 32, &block_align, 2);
  std::memcpy(header + 34, &bits, 2);
  std::memcpy(header + 36, "data\0\0\0\0", 8);
  file_.write(reinterpret_cast<const char*>(header), sizeof(header));
}

bool WavFileWriter::Write(const BYTE* data, size_t count) {
  if (!file_.is_open() || finished_) {
    return false;
  }
  file_.write(reinterpret_cast<const char*>(data),
              static_cast<std::streamsize>(count));
  if (!file_.good()) {
    return false;
  }
  data_bytes_ += count;
  return true;
}

void WavFileWriter::Finish() {
  if (finished_ || !file_.is_open()) {
    return;
  }
  finished_ = true;
  const uint32_t riff_size = static_cast<uint32_t>(36 + data_bytes_);
  const uint32_t data_size = static_cast<uint32_t>(data_bytes_);
  file_.seekp(4);
  file_.write(reinterpret_cast<const char*>(&riff_size), 4);
  file_.seekp(40);
  file_.write(reinterpret_cast<const char*>(&data_size), 4);
  file_.close();
}

}  // namespace xue_hua_audio_windows
