// Abstract PCM file writer used by the Windows capture thread.
// 供 Windows 采集线程使用的抽象 PCM 文件写入器。
#ifndef XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_PCM_FILE_WRITER_H_
#define XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_PCM_FILE_WRITER_H_

#include <windows.h>

#include <cstddef>

namespace xue_hua_audio_windows {

class PcmFileWriter {
 public:
  virtual ~PcmFileWriter() = default;

  // Appends `count` bytes of 16-bit PCM. Returns false on write failure.
  virtual bool Write(const BYTE* data, size_t count) = 0;

  // Finalizes the file.
  virtual void Finish() = 0;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_RECORDER_WRITER_PCM_FILE_WRITER_H_
