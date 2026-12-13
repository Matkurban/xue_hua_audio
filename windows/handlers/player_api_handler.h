// Playback host API handler backed by WindowsPlayer (IMFMediaEngine).
// 基于 WindowsPlayer（IMFMediaEngine）的播放 Host API 处理器。
#ifndef XUE_HUA_AUDIO_WINDOWS_HANDLERS_PLAYER_API_HANDLER_H_
#define XUE_HUA_AUDIO_WINDOWS_HANDLERS_PLAYER_API_HANDLER_H_

#include <flutter/binary_messenger.h>

#include <map>
#include <memory>
#include <optional>
#include <string>

#include "bridge/main_thread_dispatcher.h"
#include "messages.g.h"
#include "player/windows_player.h"

namespace xue_hua_audio_windows {

class PlayerApiHandler : public AudioPlayerHostApi {
 public:
  PlayerApiHandler(flutter::BinaryMessenger* messenger,
                   std::shared_ptr<MainThreadDispatcher> dispatcher);
  ~PlayerApiHandler() override;

  ErrorOr<int64_t> CreatePlayer() override;
  void SetSource(int64_t player_id, const AudioSourceMessage& source,
                 std::function<void(ErrorOr<std::optional<int64_t>> reply)>
                     result) override;
  std::optional<FlutterError> Play(int64_t player_id) override;
  std::optional<FlutterError> Pause(int64_t player_id) override;
  std::optional<FlutterError> Stop(int64_t player_id) override;
  void SeekTo(int64_t player_id, int64_t position_ms,
              std::function<void(std::optional<FlutterError> reply)> result)
      override;
  std::optional<FlutterError> SetVolume(int64_t player_id,
                                        double volume) override;
  std::optional<FlutterError> SetSpeed(int64_t player_id,
                                       double speed) override;
  std::optional<FlutterError> SetLooping(int64_t player_id,
                                         bool looping) override;
  ErrorOr<int64_t> GetPosition(int64_t player_id) override;
  ErrorOr<std::optional<int64_t>> GetDuration(int64_t player_id) override;
  void ListOutputDevices(
      std::function<void(ErrorOr<flutter::EncodableList> reply)> result)
      override;
  void GetOutputDevice(
      int64_t player_id,
      std::function<void(ErrorOr<std::optional<AudioDeviceMessage>> reply)>
          result) override;
  void SetOutputDevice(int64_t player_id, const std::string* device_id,
                       std::function<void(std::optional<FlutterError> reply)>
                           result) override;
  std::optional<FlutterError> DisposePlayer(int64_t player_id) override;

  void DisposeAll();

 private:
  WindowsPlayer* PlayerOf(int64_t id);

  flutter::BinaryMessenger* messenger_;
  std::shared_ptr<MainThreadDispatcher> dispatcher_;
  std::map<int64_t, std::unique_ptr<WindowsPlayer>> players_;
  int64_t next_player_id_ = 1;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_HANDLERS_PLAYER_API_HANDLER_H_
