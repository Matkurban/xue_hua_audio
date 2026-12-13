// WASAPI-based microphone recording instance.
// 基于 WASAPI 的麦克风录音实例。
#ifndef XUE_HUA_AUDIO_WINDOWS_RECORDER_WINDOWS_RECORDER_H_
#define XUE_HUA_AUDIO_WINDOWS_RECORDER_WINDOWS_RECORDER_H_

#include <flutter/binary_messenger.h>

#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <thread>

#include "bridge/event_stream.h"
#include "bridge/main_thread_dispatcher.h"
#include "messages.g.h"
#include "recorder/recorder_start_error.h"
#include "recorder/writer/pcm_file_writer.h"

namespace xue_hua_audio_windows {

class WindowsRecorder {
 public:
  WindowsRecorder(flutter::BinaryMessenger* messenger,
                  std::shared_ptr<MainThreadDispatcher> dispatcher,
                  int64_t id);
  ~WindowsRecorder();

  std::optional<RecorderStartError> Start(const RecordConfigMessage& config,
                                          const std::string& path);
  void Pause();
  void Resume();
  std::optional<std::string> Stop();
  void Cancel();

  bool SetInputDevice(const std::optional<std::string>& device_id);
  const std::optional<std::string>& InputDeviceId() const {
    return preferred_device_id_;
  }

 private:
  void CaptureLoop(int64_t amplitude_interval_ms);
  void StopThread();
  void EmitState(const std::string& state);

  std::unique_ptr<EventStream> events_;
  std::shared_ptr<MainThreadDispatcher> dispatcher_;

  std::thread thread_;
  std::atomic<bool> running_{false};
  std::atomic<bool> paused_{false};

  void* audio_client_ = nullptr;    // IAudioClient*
  void* capture_client_ = nullptr;  // IAudioCaptureClient*
  std::unique_ptr<PcmFileWriter> writer_;
  int sample_rate_ = 44100;
  int channels_ = 1;

  std::string output_path_;
  bool recorded_ = false;
  std::optional<std::string> preferred_device_id_;
  double max_db_ = -160.0;

  std::shared_ptr<int> alive_ = std::make_shared<int>(0);
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_RECORDER_WINDOWS_RECORDER_H_
