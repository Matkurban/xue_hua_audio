// AAC-LC writer backed by Media Foundation Sink Writer producing .m4a.
// 基于 Media Foundation Sink Writer 的 AAC-LC 写入器（输出 .m4a）。
#ifndef XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_AAC_FILE_WRITER_H_
#define XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_AAC_FILE_WRITER_H_

#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <cstddef>
#include <string>

#include "recorder/writer/pcm_file_writer.h"

namespace xue_hua_audio_windows {

class AacFileWriter : public PcmFileWriter {
 public:
  AacFileWriter(const std::string& path, int sample_rate, int channels,
                int bit_rate);
  ~AacFileWriter() override = default;

  bool IsOpen() const { return writer_ != nullptr; }
  bool Write(const BYTE* data, size_t count) override;
  void Finish() override;

 private:
  Microsoft::WRL::ComPtr<IMFSinkWriter> writer_;
  DWORD stream_index_ = 0;
  LONGLONG presentation_time_ = 0;
  LONGLONG bytes_per_second_ = 1;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_AAC_FILE_WRITER_H_
