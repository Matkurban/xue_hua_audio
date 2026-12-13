#ifndef XUE_HUA_AUDIO_LINUX_HANDLERS_PLAYER_API_HANDLER_H_
#define XUE_HUA_AUDIO_LINUX_HANDLERS_PLAYER_API_HANDLER_H_

#include <flutter_linux/flutter_linux.h>

#include <cstdint>
#include <map>
#include <memory>

#include "messages.g.h"
#include "player/linux_player.h"

namespace xue_hua_audio {

// Handles Pigeon AudioPlayerHostApi calls and manages LinuxPlayer instances.
class PlayerApiHandler {
 public:
  explicit PlayerApiHandler(FlBinaryMessenger* messenger);
  PlayerApiHandler(const PlayerApiHandler&) = delete;
  PlayerApiHandler& operator=(const PlayerApiHandler&) = delete;
  ~PlayerApiHandler();

  static const XhaMessagesAudioPlayerHostApiVTable* VTable();

 private:
  LinuxPlayer* PlayerOf(int64_t id);

  static XhaMessagesAudioPlayerHostApiCreatePlayerResponse* HandleCreatePlayer(
      gpointer user_data);
  static void HandleSetSource(
      int64_t player_id,
      XhaMessagesAudioSourceMessage* source,
      XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
      gpointer user_data);
  static XhaMessagesAudioPlayerHostApiPlayResponse* HandlePlay(
      int64_t player_id, gpointer user_data);
  static XhaMessagesAudioPlayerHostApiPauseResponse* HandlePause(
      int64_t player_id, gpointer user_data);
  static XhaMessagesAudioPlayerHostApiStopResponse* HandleStop(
      int64_t player_id, gpointer user_data);
  static void HandleSeekTo(
      int64_t player_id,
      int64_t position_ms,
      XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
      gpointer user_data);
  static XhaMessagesAudioPlayerHostApiSetVolumeResponse* HandleSetVolume(
      int64_t player_id, double volume, gpointer user_data);
  static XhaMessagesAudioPlayerHostApiSetSpeedResponse* HandleSetSpeed(
      int64_t player_id, double speed, gpointer user_data);
  static XhaMessagesAudioPlayerHostApiSetLoopingResponse* HandleSetLooping(
      int64_t player_id, gboolean looping, gpointer user_data);
  static XhaMessagesAudioPlayerHostApiGetPositionResponse* HandleGetPosition(
      int64_t player_id, gpointer user_data);
  static XhaMessagesAudioPlayerHostApiGetDurationResponse* HandleGetDuration(
      int64_t player_id, gpointer user_data);
  static void HandleListOutputDevices(
      XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
      gpointer user_data);
  static void HandleGetOutputDevice(
      int64_t player_id,
      XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
      gpointer user_data);
  static void HandleSetOutputDevice(
      int64_t player_id,
      const gchar* device_id,
      XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
      gpointer user_data);
  static XhaMessagesAudioPlayerHostApiDisposePlayerResponse*
  HandleDisposePlayer(int64_t player_id, gpointer user_data);

  FlBinaryMessenger* messenger_;
  std::map<int64_t, std::unique_ptr<LinuxPlayer>> players_;
  int64_t next_player_id_ = 1;
};

}  // namespace xue_hua_audio

#endif  // XUE_HUA_AUDIO_LINUX_HANDLERS_PLAYER_API_HANDLER_H_
