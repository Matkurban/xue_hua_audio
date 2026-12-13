#include "player/linux_player.h"

#include <cmath>

#include "bridge/audio_device_monitor.h"

namespace xue_hua_audio {

std::unique_ptr<LinuxPlayer> LinuxPlayer::Create(FlBinaryMessenger* messenger,
                                                 int64_t player_id) {
  std::unique_ptr<LinuxPlayer> player(new LinuxPlayer());
  player->events_ = EventStream::Create(
      messenger, "xue_hua_audio/player_events_" + std::to_string(player_id));
  player->playbin_ = gst_element_factory_make("playbin", nullptr);
  if (player->playbin_ == nullptr) {
    return nullptr;
  }
  player->source_setup_handler_id_ = g_signal_connect(
      player->playbin_, "source-setup", G_CALLBACK(OnSourceSetup), player.get());
  GstBus* gst_bus = gst_element_get_bus(player->playbin_);
  player->bus_watch_id_ =
      gst_bus_add_watch(gst_bus, OnBusMessage, player.get());
  gst_object_unref(gst_bus);
  return player;
}

LinuxPlayer::~LinuxPlayer() {
  if (source_setup_handler_id_ != 0 && playbin_ != nullptr) {
    g_signal_handler_disconnect(playbin_, source_setup_handler_id_);
    source_setup_handler_id_ = 0;
  }
  if (bus_watch_id_ != 0) {
    g_source_remove(bus_watch_id_);
    bus_watch_id_ = 0;
  }
  if (playbin_ != nullptr) {
    gst_element_set_state(playbin_, GST_STATE_NULL);
    gst_object_unref(playbin_);
    playbin_ = nullptr;
  }
  if (pending_load_ != nullptr) {
    g_autoptr(XhaMessagesAudioPlayerHostApiResponseHandle) handle =
        pending_load_;
    pending_load_ = nullptr;
    xha_messages_audio_player_host_api_respond_error_set_source(
        handle, "instanceNotFound", "Player disposed", nullptr);
  }
  ResolvePendingSeek();
}

void LinuxPlayer::SetSource(
    XhaMessagesAudioSourceMessage* source,
    XhaMessagesAudioPlayerHostApiResponseHandle* response_handle) {
  if (pending_load_ != nullptr) {
    g_autoptr(XhaMessagesAudioPlayerHostApiResponseHandle) previous =
        pending_load_;
    pending_load_ = nullptr;
    xha_messages_audio_player_host_api_respond_error_set_source(
        previous, "sourceLoadFailed", "Replaced by a newer setSource call",
        nullptr);
  }
  ResolvePendingSeek();

  const gchar* uri_value = xha_messages_audio_source_message_get_uri(source);
  std::string uri;
  pending_headers_.clear();
  switch (xha_messages_audio_source_message_get_type_(source)) {
    case XUE_HUA_AUDIO_SOURCE_TYPE_MESSAGE_URL: {
      uri = uri_value != nullptr ? uri_value : "";
      FlValue* headers_value =
          xha_messages_audio_source_message_get_headers(source);
      if (headers_value != nullptr &&
          fl_value_get_type(headers_value) == FL_VALUE_TYPE_MAP) {
        const size_t length = fl_value_get_length(headers_value);
        for (size_t i = 0; i < length; ++i) {
          FlValue* key = fl_value_get_map_key(headers_value, i);
          FlValue* val = fl_value_get_map_value(headers_value, i);
          if (key != nullptr && val != nullptr &&
              fl_value_get_type(key) == FL_VALUE_TYPE_STRING &&
              fl_value_get_type(val) == FL_VALUE_TYPE_STRING) {
            const gchar* k = fl_value_get_string(key);
            const gchar* v = fl_value_get_string(val);
            if (k != nullptr && *k != '\0' && v != nullptr) {
              pending_headers_[k] = v;
            }
          }
        }
      }
      break;
    }
    case XUE_HUA_AUDIO_SOURCE_TYPE_MESSAGE_FILE: {
      if (uri_value != nullptr && *uri_value != '\0') {
        g_autofree gchar* file_uri = gst_filename_to_uri(uri_value, nullptr);
        uri = file_uri != nullptr ? file_uri : "";
      }
      break;
    }
    case XUE_HUA_AUDIO_SOURCE_TYPE_MESSAGE_ASSET: {
      if (uri_value != nullptr && *uri_value != '\0') {
        g_autofree gchar* exe_path = g_file_read_link("/proc/self/exe", nullptr);
        g_autofree gchar* dir =
            g_path_get_dirname(exe_path != nullptr ? exe_path : ".");
        g_autofree gchar* asset_path = g_build_filename(
            dir, "data", "flutter_assets", uri_value, nullptr);
        g_autofree gchar* file_uri = gst_filename_to_uri(asset_path, nullptr);
        uri = file_uri != nullptr ? file_uri : "";
      }
      break;
    }
  }

  if (uri.empty()) {
    xha_messages_audio_player_host_api_respond_error_set_source(
        response_handle, "sourceLoadFailed", "Audio source URI is invalid",
        nullptr);
    return;
  }

  pending_load_ = XHA_MESSAGES_AUDIO_PLAYER_HOST_API_RESPONSE_HANDLE(
      g_object_ref(response_handle));
  started_once_ = false;
  stopped_by_user_ = false;
  last_state_.clear();
  EmitState("loading");

  gst_element_set_state(playbin_, GST_STATE_NULL);
  g_object_set(playbin_, "uri", uri.c_str(), nullptr);
  if (gst_element_set_state(playbin_, GST_STATE_PAUSED) ==
      GST_STATE_CHANGE_FAILURE) {
    g_clear_object(&pending_load_);
    xha_messages_audio_player_host_api_respond_error_set_source(
        response_handle, "sourceLoadFailed", "Failed to start loading",
        nullptr);
  }
}

void LinuxPlayer::Play() {
  stopped_by_user_ = false;
  if (last_state_ == "completed") {
    Seek(0);
    last_state_.clear();
  }
  gst_element_set_state(playbin_, GST_STATE_PLAYING);
}

void LinuxPlayer::Pause() {
  gst_element_set_state(playbin_, GST_STATE_PAUSED);
}

void LinuxPlayer::Stop() {
  stopped_by_user_ = true;
  gst_element_set_state(playbin_, GST_STATE_PAUSED);
  Seek(0);
  EmitState("stopped");
}

void LinuxPlayer::SeekTo(
    int64_t position_ms,
    XhaMessagesAudioPlayerHostApiResponseHandle* response_handle) {
  ResolvePendingSeek();
  const int64_t clamped_ms = position_ms < 0 ? 0 : position_ms;
  pending_seek_ = XHA_MESSAGES_AUDIO_PLAYER_HOST_API_RESPONSE_HANDLE(
      g_object_ref(response_handle));
  if (!Seek(clamped_ms)) {
    g_clear_object(&pending_seek_);
    if (last_state_ == "completed") {
      EmitState("ready");
    }
    xha_messages_audio_player_host_api_respond_seek_to(response_handle);
  }
}

void LinuxPlayer::SetVolume(double volume) {
  g_object_set(playbin_, "volume", CLAMP(volume, 0.0, 1.0), nullptr);
}

bool LinuxPlayer::SetSpeed(double speed) {
  if (!std::isfinite(speed) || speed <= 0.0) {
    return false;
  }
  speed_ = speed;
  Seek(PositionMs());
  return true;
}

void LinuxPlayer::SetLooping(bool looping) { looping_ = looping; }

int64_t LinuxPlayer::DurationMs() const {
  gint64 nanos = 0;
  if (playbin_ == nullptr ||
      !gst_element_query_duration(playbin_, GST_FORMAT_TIME, &nanos) ||
      nanos < 0) {
    return -1;
  }
  return nanos / GST_MSECOND;
}

int64_t LinuxPlayer::PositionMs() const {
  gint64 nanos = 0;
  if (playbin_ == nullptr ||
      !gst_element_query_position(playbin_, GST_FORMAT_TIME, &nanos) ||
      nanos < 0) {
    return 0;
  }
  return nanos / GST_MSECOND;
}

void LinuxPlayer::SetOutputDevice(
    const gchar* device_id,
    XhaMessagesAudioPlayerHostApiResponseHandle* response_handle) {
  if (device_id == nullptr || *device_id == '\0') {
    g_object_set(playbin_, "audio-sink", nullptr, nullptr);
    output_device_id_.clear();
    xha_messages_audio_player_host_api_respond_set_output_device(
        response_handle);
    return;
  }
  GstDevice* device = AudioDeviceMonitor::FindDevice("Audio/Sink", device_id);
  if (device == nullptr) {
    xha_messages_audio_player_host_api_respond_error_set_output_device(
        response_handle, "deviceNotFound",
        "No output device with the given id", nullptr);
    return;
  }
  GstElement* sink = gst_device_create_element(device, nullptr);
  gst_object_unref(device);
  if (sink == nullptr) {
    xha_messages_audio_player_host_api_respond_error_set_output_device(
        response_handle, "playbackFailed",
        "Cannot create an element for the output device", nullptr);
    return;
  }
  g_object_set(playbin_, "audio-sink", sink, nullptr);
  output_device_id_ = device_id;
  xha_messages_audio_player_host_api_respond_set_output_device(response_handle);
}

void LinuxPlayer::EmitState(const char* state) {
  if (last_state_ == state) {
    return;
  }
  last_state_ = state;
  events_->SendState(state);
}

void LinuxPlayer::EmitDuration(int64_t duration_ms) {
  if (duration_ms == reported_duration_ms_) {
    return;
  }
  reported_duration_ms_ = duration_ms;
  FlValue* map = fl_value_new_map();
  fl_value_set_string_take(map, "type", fl_value_new_string("duration"));
  fl_value_set_string_take(map, "durationMs",
                           duration_ms < 0 ? fl_value_new_null()
                                           : fl_value_new_int(duration_ms));
  events_->Send(map);
}

bool LinuxPlayer::Seek(int64_t position_ms) {
  const int64_t clamped_ms = position_ms < 0 ? 0 : position_ms;
  return gst_element_seek(
      playbin_, speed_, GST_FORMAT_TIME,
      static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE),
      GST_SEEK_TYPE_SET, clamped_ms * GST_MSECOND, GST_SEEK_TYPE_NONE,
      GST_CLOCK_TIME_NONE);
}

void LinuxPlayer::ResolvePendingSeek() {
  if (pending_seek_ != nullptr) {
    g_autoptr(XhaMessagesAudioPlayerHostApiResponseHandle) handle =
        pending_seek_;
    pending_seek_ = nullptr;
    xha_messages_audio_player_host_api_respond_seek_to(handle);
  }
}

void LinuxPlayer::OnSourceSetup(GstElement* /*playbin*/,
                                GstElement* source,
                                gpointer user_data) {
  auto* player = static_cast<LinuxPlayer*>(user_data);
  if (source == nullptr || player->pending_headers_.empty()) {
    return;
  }
  if (g_object_class_find_property(G_OBJECT_GET_CLASS(source),
                                   "extra-headers") == nullptr) {
    return;
  }
  GstStructure* headers = gst_structure_new_empty("extra-headers");
  for (const auto& entry : player->pending_headers_) {
    gst_structure_set(headers, entry.first.c_str(), G_TYPE_STRING,
                      entry.second.c_str(), nullptr);
  }
  g_object_set(source, "extra-headers", headers, nullptr);
  gst_structure_free(headers);
}

gboolean LinuxPlayer::OnBusMessage(GstBus* /*bus*/,
                                   GstMessage* message,
                                   gpointer user_data) {
  auto* player = static_cast<LinuxPlayer*>(user_data);
  switch (GST_MESSAGE_TYPE(message)) {
    case GST_MESSAGE_ASYNC_DONE: {
      if (player->pending_load_ != nullptr) {
        g_autoptr(XhaMessagesAudioPlayerHostApiResponseHandle) handle =
            player->pending_load_;
        player->pending_load_ = nullptr;
        const int64_t duration = player->DurationMs();
        player->reported_duration_ms_ = -2;
        player->EmitDuration(duration);
        player->EmitState("ready");
        int64_t duration_value = duration;
        xha_messages_audio_player_host_api_respond_set_source(
            handle, duration < 0 ? nullptr : &duration_value);
      }
      if (player->pending_seek_ != nullptr) {
        if (player->last_state_ == "completed") {
          player->EmitState("ready");
        }
        player->ResolvePendingSeek();
      }
      break;
    }
    case GST_MESSAGE_STATE_CHANGED: {
      if (GST_MESSAGE_SRC(message) != GST_OBJECT(player->playbin_)) {
        break;
      }
      GstState old_state, new_state, pending;
      gst_message_parse_state_changed(message, &old_state, &new_state,
                                      &pending);
      if (new_state == GST_STATE_PLAYING) {
        player->started_once_ = true;
        player->EmitState("playing");
      } else if (new_state == GST_STATE_PAUSED &&
                 old_state == GST_STATE_PLAYING) {
        if (player->stopped_by_user_) {
          player->EmitState("stopped");
        } else if (player->last_state_ != "completed") {
          player->EmitState("paused");
        }
      }
      break;
    }
    case GST_MESSAGE_DURATION_CHANGED: {
      const int64_t duration = player->DurationMs();
      if (duration >= 0) {
        player->EmitDuration(duration);
      }
      break;
    }
    case GST_MESSAGE_EOS: {
      int64_t duration = player->DurationMs();
      const int64_t position = player->PositionMs();
      if (duration < 0 || position > duration) {
        duration = position;
      }
      player->EmitDuration(duration);
      if (player->looping_) {
        player->Seek(0);
        break;
      }
      gst_element_set_state(player->playbin_, GST_STATE_PAUSED);
      player->EmitState("completed");
      break;
    }
    case GST_MESSAGE_ERROR: {
      g_autoptr(GError) error = nullptr;
      g_autofree gchar* debug = nullptr;
      gst_message_parse_error(message, &error, &debug);
      const char* text = error != nullptr ? error->message : "Unknown error";
      if (player->pending_load_ != nullptr) {
        g_autoptr(XhaMessagesAudioPlayerHostApiResponseHandle) handle =
            player->pending_load_;
        player->pending_load_ = nullptr;
        xha_messages_audio_player_host_api_respond_error_set_source(
            handle, "sourceLoadFailed", text, nullptr);
      } else {
        player->events_->SendError("playbackFailed", text);
        player->EmitState("error");
      }
      player->ResolvePendingSeek();
      gst_element_set_state(player->playbin_, GST_STATE_NULL);
      break;
    }
    default:
      break;
  }
  return TRUE;
}

}  // namespace xue_hua_audio
