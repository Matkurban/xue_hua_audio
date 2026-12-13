// Streaming WAV writer for Windows capture.
// Windows 采集流式 WAV 写入器。
#ifndef XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_WAV_FILE_WRITER_H_
#define XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_WAV_FILE_WRITER_H_

#include <cstddef>
#include <fstream>
#include <string>

#include "recorder/writer/pcm_file_writer.h"

namespace xue_hua_audio_windows {

class WavFileWriter : public PcmFileWriter {
 public:
  WavFileWriter(const std::string& path, int sample_rate, int channels);
  ~WavFileWriter() override = default;

  bool IsOpen() const { return file_.is_open(); }
  bool Write(const BYTE* data, size_t count) override;
  void Finish() override;

 private:
  std::ofstream file_;
  size_t data_bytes_ = 0;
  bool finished_ = false;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_WAV_FILE_WRITER_H_
