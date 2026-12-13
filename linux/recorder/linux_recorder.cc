#include "recorder/linux_recorder.h"

#include <glib/gstdio.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <vector>

#include "bridge/audio_device_monitor.h"

namespace xue_hua_audio {

std::unique_ptr<LinuxRecorder> LinuxRecorder::Create(
    FlBinaryMessenger* messenger, int64_t recorder_id) {
  std::unique_ptr<LinuxRecorder> recorder(new LinuxRecorder());
  recorder->events_ = EventStream::Create(
      messenger,
      "xue_hua_audio/recorder_events_" + std::to_string(recorder_id));
  return recorder;
}

LinuxRecorder::~LinuxRecorder() {
  const bool was_recording = recording_;
  const std::string active_path = output_path_;
  if (pending_stop_ != nullptr) {
    g_autoptr(XhaMessagesAudioRecorderHostApiResponseHandle) handle =
        pending_stop_;
    pending_stop_ = nullptr;
    if (cancel_requested_) {
      xha_messages_audio_recorder_host_api_respond_cancel(handle);
    } else {
      xha_messages_audio_recorder_host_api_respond_error_stop(
          handle, "instanceNotFound", "Recorder disposed", nullptr);
    }
  }
  Teardown();
  if (was_recording && !active_path.empty()) {
    std::remove(active_path.c_str());
  }
  output_path_.clear();
}

void LinuxRecorder::SetInputDevice(
    const gchar* device_id,
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle) {
  if (recording_) {
    xha_messages_audio_recorder_host_api_respond_error_set_input_device(
        response_handle, "invalidState",
        "Cannot switch the input device while recording on Linux", nullptr);
    return;
  }
  if (device_id == nullptr || *device_id == '\0') {
    preferred_device_id_.clear();
    xha_messages_audio_recorder_host_api_respond_set_input_device(
        response_handle);
    return;
  }
  GstDevice* device = AudioDeviceMonitor::FindDevice("Audio/Source", device_id);
  if (device == nullptr) {
    xha_messages_audio_recorder_host_api_respond_error_set_input_device(
        response_handle, "deviceNotFound",
        "No input device with the given id", nullptr);
    return;
  }
  gst_object_unref(device);
  preferred_device_id_ = device_id;
  xha_messages_audio_recorder_host_api_respond_set_input_device(
      response_handle);
}

void LinuxRecorder::Start(
    XhaMessagesRecordConfigMessage* config,
    const gchar* path,
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle) {
  if (recording_ || pending_stop_ != nullptr) {
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, "invalidState", "Recorder is already recording",
        nullptr);
    return;
  }
  if (path == nullptr || *path == '\0') {
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, "recordingFailed", "Output path cannot be empty",
        nullptr);
    return;
  }

  g_autofree gchar* parent = g_path_get_dirname(path);
  const bool has_parent = parent != nullptr && *parent != '\0' &&
                          std::strcmp(parent, ".") != 0;
  if (has_parent && g_mkdir_with_parents(parent, 0755) != 0) {
    const int err = errno;
    const char* code = (err == EACCES || err == EPERM || err == EROFS)
                           ? "permissionDenied"
                           : "recordingFailed";
    const std::string message =
        std::string("Cannot create output directory: ") + std::strerror(err);
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, code, message.c_str(), nullptr);
    return;
  }
  const gchar* writable_dir = has_parent ? parent : ".";
  if (g_access(writable_dir, W_OK | X_OK) != 0) {
    const int err = errno;
    const char* code = (err == EACCES || err == EPERM || err == EROFS)
                           ? "permissionDenied"
                           : "recordingFailed";
    const std::string message =
        std::string("Output directory is not writable: ") + std::strerror(err);
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, code, message.c_str(), nullptr);
    return;
  }

  const int64_t sample_rate =
      xha_messages_record_config_message_get_sample_rate(config);
  const int64_t channels =
      xha_messages_record_config_message_get_num_channels(config);
  const int64_t interval_ms =
      xha_messages_record_config_message_get_amplitude_interval_ms(config);

  std::string encoder_branch;
  std::vector<const char*> required_factories;
  switch (xha_messages_record_config_message_get_encoder(config)) {
    case XUE_HUA_AUDIO_ENCODER_MESSAGE_WAV:
      encoder_branch = "wavenc";
      required_factories = {"wavenc"};
      break;
    case XUE_HUA_AUDIO_ENCODER_MESSAGE_OPUS:
      encoder_branch =
          "audioresample ! audio/x-raw,rate=48000 ! opusenc ! oggmux";
      required_factories = {"opusenc", "oggmux"};
      break;
    case XUE_HUA_AUDIO_ENCODER_MESSAGE_AAC_LC:
      encoder_branch = "avenc_aac ! mp4mux";
      required_factories = {"avenc_aac", "mp4mux"};
      break;
  }

  for (const char* factory_name : required_factories) {
    if (!HasElementFactory(factory_name)) {
      std::string message =
          std::string("Required GStreamer plugin is missing: ") + factory_name;
      xha_messages_audio_recorder_host_api_respond_error_start(
          response_handle, "unsupportedEncoder", message.c_str(), nullptr);
      return;
    }
  }

  const gchar* config_device =
      xha_messages_record_config_message_get_device_id(config);
  std::string wanted_device_id = preferred_device_id_;
  if (config_device != nullptr && *config_device != '\0') {
    wanted_device_id = config_device;
  }

  GstElement* source = nullptr;
  if (!wanted_device_id.empty()) {
    GstDevice* device =
        AudioDeviceMonitor::FindDevice("Audio/Source", wanted_device_id);
    if (device == nullptr) {
      xha_messages_audio_recorder_host_api_respond_error_start(
          response_handle, "deviceNotFound",
          "No input device with the given id", nullptr);
      return;
    }
    source = gst_device_create_element(device, nullptr);
    gst_object_unref(device);
  } else {
    source = gst_element_factory_make("autoaudiosrc", nullptr);
  }
  if (source == nullptr) {
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, "recordingFailed",
        "Cannot create the audio capture source", nullptr);
    return;
  }

  g_autofree gchar* description = g_strdup_printf(
      "audioconvert ! audioresample ! "
      "audio/x-raw,rate=%d,channels=%d ! "
      "level name=xh_level interval=%" G_GINT64_FORMAT " ! %s ! "
      "filesink name=xh_sink",
      static_cast<int>(sample_rate), static_cast<int>(channels),
      interval_ms * GST_MSECOND, encoder_branch.c_str());

  g_autoptr(GError) error = nullptr;
  GstElement* chain =
      gst_parse_bin_from_description(description, TRUE, &error);
  if (chain == nullptr) {
    gst_object_unref(source);
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, "recordingFailed",
        error != nullptr ? error->message
                         : "Failed to build the recording pipeline",
        nullptr);
    return;
  }

  GstElement* sink = gst_bin_get_by_name(GST_BIN(chain), "xh_sink");
  if (sink == nullptr) {
    gst_object_unref(chain);
    gst_object_unref(source);
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, "recordingFailed",
        "Failed to configure filesink element", nullptr);
    return;
  }
  g_object_set(sink, "location", path, nullptr);
  gst_object_unref(sink);

  GstElement* pipeline = gst_pipeline_new(nullptr);
  gst_bin_add_many(GST_BIN(pipeline), source, chain, nullptr);
  if (!gst_element_link(source, chain)) {
    gst_object_unref(pipeline);
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, "recordingFailed",
        "Failed to link the capture source", nullptr);
    return;
  }

  pipeline_ = pipeline;
  output_path_ = path;
  max_db_ = -160.0;
  cancel_requested_ = false;
  paused_ = false;

  GstBus* gst_bus = gst_element_get_bus(pipeline);
  bus_watch_id_ = gst_bus_add_watch(gst_bus, OnBusMessage, this);
  gst_object_unref(gst_bus);

  if (gst_element_set_state(pipeline, GST_STATE_PLAYING) ==
      GST_STATE_CHANGE_FAILURE) {
    Teardown();
    std::remove(output_path_.c_str());
    output_path_.clear();
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, "recordingFailed", "Failed to start the pipeline",
        nullptr);
    return;
  }

  recording_ = true;
  EmitState("recording");
  xha_messages_audio_recorder_host_api_respond_start(response_handle);
}

void LinuxRecorder::Pause() {
  if (recording_ && !paused_ && pipeline_ != nullptr) {
    gst_element_set_state(pipeline_, GST_STATE_PAUSED);
    paused_ = true;
    EmitState("paused");
  }
}

void LinuxRecorder::Resume() {
  if (recording_ && paused_ && pipeline_ != nullptr) {
    gst_element_set_state(pipeline_, GST_STATE_PLAYING);
    paused_ = false;
    EmitState("recording");
  }
}

void LinuxRecorder::Finish(
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
    bool cancel) {
  if (pending_stop_ != nullptr) {
    if (cancel) {
      xha_messages_audio_recorder_host_api_respond_cancel(response_handle);
    } else {
      xha_messages_audio_recorder_host_api_respond_error_stop(
          response_handle, "invalidState",
          "Recorder stop is already in progress", nullptr);
    }
    return;
  }
  if (!recording_ || pipeline_ == nullptr) {
    if (cancel) {
      xha_messages_audio_recorder_host_api_respond_cancel(response_handle);
    } else {
      xha_messages_audio_recorder_host_api_respond_stop(response_handle,
                                                        nullptr);
    }
    return;
  }

  cancel_requested_ = cancel;
  pending_stop_ = XHA_MESSAGES_AUDIO_RECORDER_HOST_API_RESPONSE_HANDLE(
      g_object_ref(response_handle));
  gst_element_set_state(pipeline_, GST_STATE_PLAYING);
  paused_ = false;
  gst_element_send_event(pipeline_, gst_event_new_eos());
  if (stop_timeout_id_ != 0) {
    g_source_remove(stop_timeout_id_);
  }
  stop_timeout_id_ = g_timeout_add_seconds(5, OnStopTimeout, this);
}

void LinuxRecorder::EmitState(const char* state) { events_->SendState(state); }

void LinuxRecorder::Teardown() {
  if (stop_timeout_id_ != 0) {
    g_source_remove(stop_timeout_id_);
    stop_timeout_id_ = 0;
  }
  if (bus_watch_id_ != 0) {
    g_source_remove(bus_watch_id_);
    bus_watch_id_ = 0;
  }
  if (pipeline_ != nullptr) {
    gst_element_set_state(pipeline_, GST_STATE_NULL);
    gst_object_unref(pipeline_);
    pipeline_ = nullptr;
  }
  recording_ = false;
  paused_ = false;
}

bool LinuxRecorder::HasElementFactory(const char* factory_name) {
  GstElementFactory* factory = gst_element_factory_find(factory_name);
  if (factory == nullptr) {
    return false;
  }
  gst_object_unref(factory);
  return true;
}

gboolean LinuxRecorder::OnStopTimeout(gpointer user_data) {
  auto* recorder = static_cast<LinuxRecorder*>(user_data);
  recorder->stop_timeout_id_ = 0;
  if (recorder->pending_stop_ == nullptr) {
    return G_SOURCE_REMOVE;
  }
  g_autoptr(XhaMessagesAudioRecorderHostApiResponseHandle) handle =
      recorder->pending_stop_;
  recorder->pending_stop_ = nullptr;
  const bool cancel = recorder->cancel_requested_;
  const std::string path = std::move(recorder->output_path_);
  recorder->output_path_.clear();
  recorder->Teardown();
  recorder->EmitState("stopped");
  if (cancel) {
    if (!path.empty()) {
      std::remove(path.c_str());
    }
    xha_messages_audio_recorder_host_api_respond_cancel(handle);
  } else {
    GStatBuf st{};
    if (!path.empty() && g_stat(path.c_str(), &st) == 0 && st.st_size > 0) {
      xha_messages_audio_recorder_host_api_respond_stop(handle, path.c_str());
    } else {
      xha_messages_audio_recorder_host_api_respond_error_stop(
          handle, "recordingFailed",
          "Recording stop timed out before EOS reached the sink", nullptr);
    }
  }
  return G_SOURCE_REMOVE;
}

gboolean LinuxRecorder::OnBusMessage(GstBus* /*bus*/,
                                     GstMessage* message,
                                     gpointer user_data) {
  auto* recorder = static_cast<LinuxRecorder*>(user_data);
  switch (GST_MESSAGE_TYPE(message)) {
    case GST_MESSAGE_ELEMENT: {
      const GstStructure* structure = gst_message_get_structure(message);
      if (structure == nullptr ||
          !gst_structure_has_name(structure, "level")) {
        break;
      }
      const GValue* peaks = gst_structure_get_value(structure, "peak");
      if (peaks == nullptr || !GST_VALUE_HOLDS_ARRAY(peaks)) {
        break;
      }
      double peak_db = -160.0;
      const guint channels = gst_value_array_get_size(peaks);
      for (guint i = 0; i < channels; ++i) {
        const GValue* value = gst_value_array_get_value(peaks, i);
        if (value == nullptr) {
          continue;
        }
        const double channel_db = g_value_get_double(value);
        if (channel_db > peak_db) {
          peak_db = channel_db;
        }
      }
      if (peak_db > recorder->max_db_) {
        recorder->max_db_ = peak_db;
      }
      FlValue* map = fl_value_new_map();
      fl_value_set_string_take(map, "type", fl_value_new_string("amplitude"));
      fl_value_set_string_take(map, "current", fl_value_new_float(peak_db));
      fl_value_set_string_take(map, "max",
                               fl_value_new_float(recorder->max_db_));
      recorder->events_->Send(map);
      break;
    }
    case GST_MESSAGE_EOS: {
      const bool cancel = recorder->cancel_requested_;
      const std::string path = std::move(recorder->output_path_);
      recorder->output_path_.clear();
      recorder->Teardown();
      recorder->EmitState("stopped");
      if (recorder->pending_stop_ != nullptr) {
        g_autoptr(XhaMessagesAudioRecorderHostApiResponseHandle) handle =
            recorder->pending_stop_;
        recorder->pending_stop_ = nullptr;
        if (cancel) {
          if (!path.empty()) {
            std::remove(path.c_str());
          }
          xha_messages_audio_recorder_host_api_respond_cancel(handle);
        } else {
          xha_messages_audio_recorder_host_api_respond_stop(
              handle, path.empty() ? nullptr : path.c_str());
        }
      }
      break;
    }
    case GST_MESSAGE_ERROR: {
      g_autoptr(GError) error = nullptr;
      g_autofree gchar* debug = nullptr;
      gst_message_parse_error(message, &error, &debug);
      const char* text = error != nullptr ? error->message : "Unknown error";
      const bool cancel = recorder->cancel_requested_;
      const std::string path = std::move(recorder->output_path_);
      recorder->output_path_.clear();
      recorder->events_->SendError("recordingFailed", text);
      recorder->EmitState("error");
      if (recorder->pending_stop_ != nullptr) {
        g_autoptr(XhaMessagesAudioRecorderHostApiResponseHandle) handle =
            recorder->pending_stop_;
        recorder->pending_stop_ = nullptr;
        if (cancel) {
          xha_messages_audio_recorder_host_api_respond_cancel(handle);
        } else {
          xha_messages_audio_recorder_host_api_respond_error_stop(
              handle, "recordingFailed", text, nullptr);
        }
      }
      recorder->Teardown();
      if (cancel && !path.empty()) {
        std::remove(path.c_str());
      }
      break;
    }
    default:
      break;
  }
  return TRUE;
}

}  // namespace xue_hua_audio
