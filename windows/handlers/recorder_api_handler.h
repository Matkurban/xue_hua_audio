// Recording host API handler backed by WindowsRecorder (WASAPI).
// 基于 WindowsRecorder（WASAPI）的录音 Host API 处理器。
#ifndef XUE_HUA_AUDIO_WINDOWS_HANDLERS_RECORDER_API_HANDLER_H_
#define XUE_HUA_AUDIO_WINDOWS_HANDLERS_RECORDER_API_HANDLER_H_

#include <flutter/binary_messenger.h>

#include <map>
#include <memory>
#include <optional>
#include <string>

#include "bridge/main_thread_dispatcher.h"
#include "messages.g.h"
#include "recorder/windows_recorder.h"

namespace xue_hua_audio_windows {

class RecorderApiHandler : public AudioRecorderHostApi {
 public:
  RecorderApiHandler(flutter::BinaryMessenger* messenger,
                     std::shared_ptr<MainThreadDispatcher> dispatcher);
  ~RecorderApiHandler() override;

  ErrorOr<int64_t> CreateRecorder() override;
  void HasPermission(
      std::function<void(ErrorOr<bool> reply)> result) override;
  void ListInputDevices(
      std::function<void(ErrorOr<flutter::EncodableList> reply)> result)
      override;
  void GetInputDevice(
      int64_t recorder_id,
      std::function<void(ErrorOr<std::optional<AudioDeviceMessage>> reply)>
          result) override;
  void SetInputDevice(int64_t recorder_id, const std::string* device_id,
                      std::function<void(std::optional<FlutterError> reply)>
                          result) override;
  void Start(int64_t recorder_id, const RecordConfigMessage& config,
             const std::string& path,
             std::function<void(std::optional<FlutterError> reply)> result)
      override;
  std::optional<FlutterError> Pause(int64_t recorder_id) override;
  std::optional<FlutterError> Resume(int64_t recorder_id) override;
  void Stop(int64_t recorder_id,
            std::function<void(ErrorOr<std::optional<std::string>> reply)>
                result) override;
  void Cancel(int64_t recorder_id,
              std::function<void(std::optional<FlutterError> reply)> result)
      override;
  std::optional<FlutterError> DisposeRecorder(int64_t recorder_id) override;

  void DisposeAll();

 private:
  WindowsRecorder* RecorderOf(int64_t id);

  flutter::BinaryMessenger* messenger_;
  std::shared_ptr<MainThreadDispatcher> dispatcher_;
  std::map<int64_t, std::unique_ptr<WindowsRecorder>> recorders_;
  int64_t next_recorder_id_ = 1;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_HANDLERS_RECORDER_API_HANDLER_H_
