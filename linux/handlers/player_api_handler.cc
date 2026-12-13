#include "handlers/player_api_handler.h"

#include "bridge/audio_device_monitor.h"

namespace xue_hua_audio {

PlayerApiHandler::PlayerApiHandler(FlBinaryMessenger* messenger)
    : messenger_(messenger) {}

PlayerApiHandler::~PlayerApiHandler() = default;

LinuxPlayer* PlayerApiHandler::PlayerOf(int64_t id) {
  auto it = players_.find(id);
  return it == players_.end() ? nullptr : it->second.get();
}

const XhaMessagesAudioPlayerHostApiVTable* PlayerApiHandler::VTable() {
  static const XhaMessagesAudioPlayerHostApiVTable vtable = [] {
    XhaMessagesAudioPlayerHostApiVTable table = {};
    table.create_player = HandleCreatePlayer;
    table.set_source = HandleSetSource;
    table.play = HandlePlay;
    table.pause = HandlePause;
    table.stop = HandleStop;
    table.seek_to = HandleSeekTo;
    table.set_volume = HandleSetVolume;
    table.set_speed = HandleSetSpeed;
    table.set_looping = HandleSetLooping;
    table.get_position = HandleGetPosition;
    table.get_duration = HandleGetDuration;
    table.list_output_devices = HandleListOutputDevices;
    table.get_output_device = HandleGetOutputDevice;
    table.set_output_device = HandleSetOutputDevice;
    table.dispose_player = HandleDisposePlayer;
    return table;
  }();
  return &vtable;
}

XhaMessagesAudioPlayerHostApiCreatePlayerResponse*
PlayerApiHandler::HandleCreatePlayer(gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  const int64_t id = self->next_player_id_++;
  auto player = LinuxPlayer::Create(self->messenger_, id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_create_player_response_new_error(
        "playbackFailed", "GStreamer playbin element is not available",
        nullptr);
  }
  self->players_[id] = std::move(player);
  return xha_messages_audio_player_host_api_create_player_response_new(id);
}

void PlayerApiHandler::HandleSetSource(
    int64_t player_id,
    XhaMessagesAudioSourceMessage* source,
    XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    xha_messages_audio_player_host_api_respond_error_set_source(
        response_handle, "instanceNotFound", "No such player", nullptr);
    return;
  }
  player->SetSource(source, response_handle);
}

XhaMessagesAudioPlayerHostApiPlayResponse* PlayerApiHandler::HandlePlay(
    int64_t player_id, gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_play_response_new_error(
        "instanceNotFound", "No such player", nullptr);
  }
  player->Play();
  return xha_messages_audio_player_host_api_play_response_new();
}

XhaMessagesAudioPlayerHostApiPauseResponse* PlayerApiHandler::HandlePause(
    int64_t player_id, gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_pause_response_new_error(
        "instanceNotFound", "No such player", nullptr);
  }
  player->Pause();
  return xha_messages_audio_player_host_api_pause_response_new();
}

XhaMessagesAudioPlayerHostApiStopResponse* PlayerApiHandler::HandleStop(
    int64_t player_id, gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_stop_response_new_error(
        "instanceNotFound", "No such player", nullptr);
  }
  player->Stop();
  return xha_messages_audio_player_host_api_stop_response_new();
}

void PlayerApiHandler::HandleSeekTo(
    int64_t player_id,
    int64_t position_ms,
    XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    xha_messages_audio_player_host_api_respond_error_seek_to(
        response_handle, "instanceNotFound", "No such player", nullptr);
    return;
  }
  player->SeekTo(position_ms, response_handle);
}

XhaMessagesAudioPlayerHostApiSetVolumeResponse*
PlayerApiHandler::HandleSetVolume(int64_t player_id,
                                  double volume,
                                  gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_set_volume_response_new_error(
        "instanceNotFound", "No such player", nullptr);
  }
  player->SetVolume(volume);
  return xha_messages_audio_player_host_api_set_volume_response_new();
}

XhaMessagesAudioPlayerHostApiSetSpeedResponse* PlayerApiHandler::HandleSetSpeed(
    int64_t player_id, double speed, gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_set_speed_response_new_error(
        "instanceNotFound", "No such player", nullptr);
  }
  if (!player->SetSpeed(speed)) {
    return xha_messages_audio_player_host_api_set_speed_response_new_error(
        "invalidArgument", "Playback speed must be finite and > 0", nullptr);
  }
  return xha_messages_audio_player_host_api_set_speed_response_new();
}

XhaMessagesAudioPlayerHostApiSetLoopingResponse*
PlayerApiHandler::HandleSetLooping(int64_t player_id,
                                   gboolean looping,
                                   gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_set_looping_response_new_error(
        "instanceNotFound", "No such player", nullptr);
  }
  player->SetLooping(looping != FALSE);
  return xha_messages_audio_player_host_api_set_looping_response_new();
}

XhaMessagesAudioPlayerHostApiGetPositionResponse*
PlayerApiHandler::HandleGetPosition(int64_t player_id, gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_get_position_response_new_error(
        "instanceNotFound", "No such player", nullptr);
  }
  return xha_messages_audio_player_host_api_get_position_response_new(
      player->PositionMs());
}

XhaMessagesAudioPlayerHostApiGetDurationResponse*
PlayerApiHandler::HandleGetDuration(int64_t player_id, gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    return xha_messages_audio_player_host_api_get_duration_response_new_error(
        "instanceNotFound", "No such player", nullptr);
  }
  int64_t duration = player->DurationMs();
  return xha_messages_audio_player_host_api_get_duration_response_new(
      duration < 0 ? nullptr : &duration);
}

void PlayerApiHandler::HandleListOutputDevices(
    XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
    gpointer /*user_data*/) {
  g_autoptr(FlValue) list = AudioDeviceMonitor::ListDevices("Audio/Sink");
  xha_messages_audio_player_host_api_respond_list_output_devices(
      response_handle, list);
}

void PlayerApiHandler::HandleGetOutputDevice(
    int64_t player_id,
    XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    xha_messages_audio_player_host_api_respond_error_get_output_device(
        response_handle, "instanceNotFound", "No such player", nullptr);
    return;
  }
  if (player->OutputDeviceId().empty()) {
    xha_messages_audio_player_host_api_respond_get_output_device(
        response_handle, nullptr);
    return;
  }
  g_autoptr(XhaMessagesAudioDeviceMessage) message =
      xha_messages_audio_device_message_new(player->OutputDeviceId().c_str(),
                                            player->OutputDeviceId().c_str());
  xha_messages_audio_player_host_api_respond_get_output_device(
      response_handle, message);
}

void PlayerApiHandler::HandleSetOutputDevice(
    int64_t player_id,
    const gchar* device_id,
    XhaMessagesAudioPlayerHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  LinuxPlayer* player = self->PlayerOf(player_id);
  if (player == nullptr) {
    xha_messages_audio_player_host_api_respond_error_set_output_device(
        response_handle, "instanceNotFound", "No such player", nullptr);
    return;
  }
  player->SetOutputDevice(device_id, response_handle);
}

XhaMessagesAudioPlayerHostApiDisposePlayerResponse*
PlayerApiHandler::HandleDisposePlayer(int64_t player_id, gpointer user_data) {
  auto* self = static_cast<PlayerApiHandler*>(user_data);
  self->players_.erase(player_id);
  return xha_messages_audio_player_host_api_dispose_player_response_new();
}

}  // namespace xue_hua_audio
