// IMFMediaEngine-based playback instance. / 基于 IMFMediaEngine 的播放实例。
#ifndef XUE_HUA_AUDIO_WINDOWS_PLAYER_WINDOWS_PLAYER_H_
#define XUE_HUA_AUDIO_WINDOWS_PLAYER_WINDOWS_PLAYER_H_

#include <flutter/binary_messenger.h>
#include <mfapi.h>
#include <mfmediaengine.h>
#include <wrl/client.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "bridge/event_stream.h"
#include "bridge/main_thread_dispatcher.h"
#include "player/media_engine_notify.h"
#include "player/player_route_result.h"

namespace xue_hua_audio_windows {

class WindowsPlayer {
 public:
  using LoadCallback =
      std::function<void(std::optional<int64_t> duration_ms,
                         const std::optional<std::string>& error)>;

  WindowsPlayer(flutter::BinaryMessenger* messenger,
                std::shared_ptr<MainThreadDispatcher> dispatcher, int64_t id);
  ~WindowsPlayer();

  void SetSource(const std::string& url, LoadCallback callback);
  void Play();
  void Pause();
  void Stop();
  void SeekTo(int64_t position_ms, std::function<void()> done);
  void SetVolume(double volume);
  void SetSpeed(double speed);
  void SetLooping(bool looping);
  int64_t Position();
  std::optional<int64_t> Duration();

  PlayerRouteResult SetOutputDevice(
      const std::optional<std::string>& device_id);
  const std::optional<std::string>& OutputDeviceId() const {
    return output_device_id_;
  }

  void OnEngineEvent(uint64_t generation, DWORD event, DWORD_PTR param1,
                     DWORD param2);

 private:
  void EmitState(const std::string& state);
  void EmitDuration(std::optional<int64_t> duration_ms);

  std::unique_ptr<EventStream> events_;
  std::shared_ptr<MainThreadDispatcher> dispatcher_;
  Microsoft::WRL::ComPtr<IMFMediaEngine> engine_;
  Microsoft::WRL::ComPtr<MediaEngineNotify> notify_;

  LoadCallback pending_load_;
  std::optional<std::optional<int64_t>> reported_duration_;
  std::function<void()> pending_seek_;
  std::optional<std::string> output_device_id_;
  uint64_t source_generation_ = 0;
  double speed_ = 1.0;
  bool started_once_ = false;
  bool stopped_by_user_ = false;
  std::string last_state_;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_PLAYER_WINDOWS_PLAYER_H_
