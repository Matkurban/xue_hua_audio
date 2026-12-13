#ifndef XUE_HUA_AUDIO_LINUX_RECORDER_LINUX_RECORDER_H_
#define XUE_HUA_AUDIO_LINUX_RECORDER_LINUX_RECORDER_H_

#include <flutter_linux/flutter_linux.h>
#include <gst/gst.h>

#include <cstdint>
#include <memory>
#include <string>

#include "bridge/event_stream.h"
#include "messages.g.h"

namespace xue_hua_audio {

// One GStreamer capture pipeline instance for audio recording.
class LinuxRecorder {
 public:
  static std::unique_ptr<LinuxRecorder> Create(FlBinaryMessenger* messenger,
                                               int64_t recorder_id);

  LinuxRecorder(const LinuxRecorder&) = delete;
  LinuxRecorder& operator=(const LinuxRecorder&) = delete;
  ~LinuxRecorder();

  bool IsRecording() const { return recording_; }
  const std::string& PreferredDeviceId() const { return preferred_device_id_; }
  void SetInputDevice(
      const gchar* device_id,
      XhaMessagesAudioRecorderHostApiResponseHandle* response_handle);
  void Start(XhaMessagesRecordConfigMessage* config,
             const gchar* path,
             XhaMessagesAudioRecorderHostApiResponseHandle* response_handle);
  void Pause();
  void Resume();
  void Finish(XhaMessagesAudioRecorderHostApiResponseHandle* response_handle,
              bool cancel);

 private:
  LinuxRecorder() = default;

  void EmitState(const char* state);
  void Teardown();
  static bool HasElementFactory(const char* factory_name);

  static gboolean OnBusMessage(GstBus* bus,
                               GstMessage* message,
                               gpointer user_data);
  static gboolean OnStopTimeout(gpointer user_data);

  GstElement* pipeline_ = nullptr;
  guint bus_watch_id_ = 0;
  std::unique_ptr<EventStream> events_;

  XhaMessagesAudioRecorderHostApiResponseHandle* pending_stop_ = nullptr;
  guint stop_timeout_id_ = 0;
  std::string output_path_;
  std::string preferred_device_id_;
  bool recording_ = false;
  bool paused_ = false;
  bool cancel_requested_ = false;
  double max_db_ = -160.0;
};

}  // namespace xue_hua_audio

#endif  // XUE_HUA_AUDIO_LINUX_RECORDER_LINUX_RECORDER_H_
