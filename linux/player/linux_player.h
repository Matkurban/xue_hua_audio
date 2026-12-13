#ifndef XUE_HUA_AUDIO_LINUX_PLAYER_LINUX_PLAYER_H_
#define XUE_HUA_AUDIO_LINUX_PLAYER_LINUX_PLAYER_H_

#include <flutter_linux/flutter_linux.h>
#include <gst/gst.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "bridge/event_stream.h"
#include "messages.g.h"

namespace xue_hua_audio {

// One GStreamer playbin-backed audio playback instance.
class LinuxPlayer {
 public:
  static std::unique_ptr<LinuxPlayer> Create(FlBinaryMessenger* messenger,
                                             int64_t player_id);

  LinuxPlayer(const LinuxPlayer&) = delete;
  LinuxPlayer& operator=(const LinuxPlayer&) = delete;
  ~LinuxPlayer();

  void SetSource(XhaMessagesAudioSourceMessage* source,
                 XhaMessagesAudioPlayerHostApiResponseHandle* response_handle);
  void Play();
  void Pause();
  void Stop();
  void SeekTo(int64_t position_ms,
              XhaMessagesAudioPlayerHostApiResponseHandle* response_handle);
  void SetVolume(double volume);
  bool SetSpeed(double speed);
  void SetLooping(bool looping);
  int64_t PositionMs() const;
  int64_t DurationMs() const;
  const std::string& OutputDeviceId() const { return output_device_id_; }
  void SetOutputDevice(
      const gchar* device_id,
      XhaMessagesAudioPlayerHostApiResponseHandle* response_handle);

 private:
  LinuxPlayer() = default;

  void EmitState(const char* state);
  void EmitDuration(int64_t duration_ms);
  bool Seek(int64_t position_ms);
  void ResolvePendingSeek();

  static gboolean OnBusMessage(GstBus* bus,
                               GstMessage* message,
                               gpointer user_data);
  static void OnSourceSetup(GstElement* playbin,
                            GstElement* source,
                            gpointer user_data);

  GstElement* playbin_ = nullptr;
  guint bus_watch_id_ = 0;
  gulong source_setup_handler_id_ = 0;
  std::unique_ptr<EventStream> events_;

  XhaMessagesAudioPlayerHostApiResponseHandle* pending_load_ = nullptr;
  XhaMessagesAudioPlayerHostApiResponseHandle* pending_seek_ = nullptr;
  std::map<std::string, std::string> pending_headers_;
  double speed_ = 1.0;
  bool looping_ = false;
  bool started_once_ = false;
  bool stopped_by_user_ = false;
  std::string last_state_;
  std::string output_device_id_;
  int64_t reported_duration_ms_ = -2;
};

}  // namespace xue_hua_audio

#endif  // XUE_HUA_AUDIO_LINUX_PLAYER_LINUX_PLAYER_H_
