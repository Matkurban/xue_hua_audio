#ifndef XUE_HUA_AUDIO_LINUX_HANDLERS_RECORDER_API_HANDLER_H_
#define XUE_HUA_AUDIO_LINUX_HANDLERS_RECORDER_API_HANDLER_H_

#include <flutter_linux/flutter_linux.h>

#include <cstdint>
#include <map>
#include <memory>

#include "messages.g.h"
#include "recorder/linux_recorder.h"

namespace xue_hua_audio {

// Handles Pigeon AudioRecorderHostApi calls and manages LinuxRecorder
// instances.
class RecorderApiHandler {
 public:
  explicit RecorderApiHandler(FlBinaryMessenger* messenger);
  RecorderApiHandler(const RecorderApiHandler&) = delete;
  RecorderApiHandler& operator=(const RecorderApiHandler&) = delete;
  ~RecorderApiHandler();

  static const XhaMessagesAudioRecorderHostApiVTable* VTable();

 private:
  LinuxRecorder* RecorderOf(int64_t id);

  static XhaMessagesAudioRecorderHostApiCreateRecorderResponse*
  HandleCreateRecorder(gpointer user_data);
  static void HandleHasPermission(
      XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
      gpointer user_data);
  static void HandleListInputDevices(
      XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
      gpointer user_data);
  static void HandleGetInputDevice(
      int64_t recorder_id,
      XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
      gpointer user_data);
  static void HandleSetInputDevice(
      int64_t recorder_id,
      const gchar* device_id,
      XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
      gpointer user_data);
  static void HandleStart(
      int64_t recorder_id,
      XhaMessagesRecordConfigMessage* config,
      const gchar* path,
      XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
      gpointer user_data);
  static XhaMessagesAudioRecorderHostApiPauseResponse* HandlePause(
      int64_t recorder_id, gpointer user_data);
  static XhaMessagesAudioRecorderHostApiResumeResponse* HandleResume(
      int64_t recorder_id, gpointer user_data);
  static void HandleStop(
      int64_t recorder_id,
      XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
      gpointer user_data);
  static void HandleCancel(
      int64_t recorder_id,
      XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
      gpointer user_data);
  static XhaMessagesAudioRecorderHostApiDisposeRecorderResponse*
  HandleDisposeRecorder(int64_t recorder_id, gpointer user_data);

  FlBinaryMessenger* messenger_;
  std::map<int64_t, std::unique_ptr<LinuxRecorder>> recorders_;
  int64_t next_recorder_id_ = 1;
};

}  // namespace xue_hua_audio

#endif  // XUE_HUA_AUDIO_LINUX_HANDLERS_RECORDER_API_HANDLER_H_
