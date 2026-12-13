#include "handlers/recorder_api_handler.h"

#include "bridge/audio_device_monitor.h"

namespace xue_hua_audio {

RecorderApiHandler::RecorderApiHandler(FlBinaryMessenger* messenger)
    : messenger_(messenger) {}

RecorderApiHandler::~RecorderApiHandler() = default;

LinuxRecorder* RecorderApiHandler::RecorderOf(int64_t id) {
  auto it = recorders_.find(id);
  return it == recorders_.end() ? nullptr : it->second.get();
}

const XhaMessagesAudioRecorderHostApiVTable* RecorderApiHandler::VTable() {
  static const XhaMessagesAudioRecorderHostApiVTable vtable = [] {
    XhaMessagesAudioRecorderHostApiVTable table = {};
    table.create_recorder = HandleCreateRecorder;
    table.has_permission = HandleHasPermission;
    table.list_input_devices = HandleListInputDevices;
    table.get_input_device = HandleGetInputDevice;
    table.set_input_device = HandleSetInputDevice;
    table.start = HandleStart;
    table.pause = HandlePause;
    table.resume = HandleResume;
    table.stop = HandleStop;
    table.cancel = HandleCancel;
    table.dispose_recorder = HandleDisposeRecorder;
    return table;
  }();
  return &vtable;
}

XhaMessagesAudioRecorderHostApiCreateRecorderResponse*
RecorderApiHandler::HandleCreateRecorder(gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  const int64_t id = self->next_recorder_id_++;
  self->recorders_[id] = LinuxRecorder::Create(self->messenger_, id);
  return xha_messages_audio_recorder_host_api_create_recorder_response_new(id);
}

void RecorderApiHandler::HandleHasPermission(
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
    gpointer /*user_data*/) {
  xha_messages_audio_recorder_host_api_respond_has_permission(response_handle,
                                                              TRUE);
}

void RecorderApiHandler::HandleListInputDevices(
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
    gpointer /*user_data*/) {
  g_autoptr(FlValue) list = AudioDeviceMonitor::ListDevices("Audio/Source");
  xha_messages_audio_recorder_host_api_respond_list_input_devices(
      response_handle, list);
}

void RecorderApiHandler::HandleGetInputDevice(
    int64_t recorder_id,
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  LinuxRecorder* recorder = self->RecorderOf(recorder_id);
  if (recorder == nullptr) {
    xha_messages_audio_recorder_host_api_respond_error_get_input_device(
        response_handle, "instanceNotFound", "No such recorder", nullptr);
    return;
  }
  if (recorder->PreferredDeviceId().empty()) {
    xha_messages_audio_recorder_host_api_respond_get_input_device(
        response_handle, nullptr);
    return;
  }
  g_autoptr(XhaMessagesAudioDeviceMessage) message =
      xha_messages_audio_device_message_new(
          recorder->PreferredDeviceId().c_str(),
          recorder->PreferredDeviceId().c_str());
  xha_messages_audio_recorder_host_api_respond_get_input_device(
      response_handle, message);
}

void RecorderApiHandler::HandleSetInputDevice(
    int64_t recorder_id,
    const gchar* device_id,
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  LinuxRecorder* recorder = self->RecorderOf(recorder_id);
  if (recorder == nullptr) {
    xha_messages_audio_recorder_host_api_respond_error_set_input_device(
        response_handle, "instanceNotFound", "No such recorder", nullptr);
    return;
  }
  recorder->SetInputDevice(device_id, response_handle);
}

void RecorderApiHandler::HandleStart(
    int64_t recorder_id,
    XhaMessagesRecordConfigMessage* config,
    const gchar* path,
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  LinuxRecorder* recorder = self->RecorderOf(recorder_id);
  if (recorder == nullptr) {
    xha_messages_audio_recorder_host_api_respond_error_start(
        response_handle, "instanceNotFound", "No such recorder", nullptr);
    return;
  }
  recorder->Start(config, path, response_handle);
}

XhaMessagesAudioRecorderHostApiPauseResponse* RecorderApiHandler::HandlePause(
    int64_t recorder_id, gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  LinuxRecorder* recorder = self->RecorderOf(recorder_id);
  if (recorder == nullptr) {
    return xha_messages_audio_recorder_host_api_pause_response_new_error(
        "instanceNotFound", "No such recorder", nullptr);
  }
  recorder->Pause();
  return xha_messages_audio_recorder_host_api_pause_response_new();
}

XhaMessagesAudioRecorderHostApiResumeResponse* RecorderApiHandler::HandleResume(
    int64_t recorder_id, gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  LinuxRecorder* recorder = self->RecorderOf(recorder_id);
  if (recorder == nullptr) {
    return xha_messages_audio_recorder_host_api_resume_response_new_error(
        "instanceNotFound", "No such recorder", nullptr);
  }
  recorder->Resume();
  return xha_messages_audio_recorder_host_api_resume_response_new();
}

void RecorderApiHandler::HandleStop(
    int64_t recorder_id,
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  LinuxRecorder* recorder = self->RecorderOf(recorder_id);
  if (recorder == nullptr) {
    xha_messages_audio_recorder_host_api_respond_error_stop(
        response_handle, "instanceNotFound", "No such recorder", nullptr);
    return;
  }
  recorder->Finish(response_handle, false);
}

void RecorderApiHandler::HandleCancel(
    int64_t recorder_id,
    XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
    gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  LinuxRecorder* recorder = self->RecorderOf(recorder_id);
  if (recorder == nullptr) {
    xha_messages_audio_recorder_host_api_respond_error_cancel(
        response_handle, "instanceNotFound", "No such recorder", nullptr);
    return;
  }
  recorder->Finish(response_handle, true);
}

XhaMessagesAudioRecorderHostApiDisposeRecorderResponse*
RecorderApiHandler::HandleDisposeRecorder(int64_t recorder_id,
                                          gpointer user_data) {
  auto* self = static_cast<RecorderApiHandler*>(user_data);
  self->recorders_.erase(recorder_id);
  return xha_messages_audio_recorder_host_api_dispose_recorder_response_new();
}

}  // namespace xue_hua_audio
