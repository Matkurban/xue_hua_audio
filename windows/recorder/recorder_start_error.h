// Structured start failure returned by WindowsRecorder::Start.
// WindowsRecorder::Start 返回的结构化启动错误信息。
#ifndef XUE_HUA_AUDIO_WINDOWS_RECORDER_RECORDER_START_ERROR_H_
#define XUE_HUA_AUDIO_WINDOWS_RECORDER_RECORDER_START_ERROR_H_

#include <string>

namespace xue_hua_audio_windows {

struct RecorderStartError {
  std::string code;
  std::string message;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_RECORDER_RECORDER_START_ERROR_H_
