#ifndef XUE_HUA_AUDIO_LINUX_BRIDGE_EVENT_STREAM_H_
#define XUE_HUA_AUDIO_LINUX_BRIDGE_EVENT_STREAM_H_

#include <flutter_linux/flutter_linux.h>

#include <memory>
#include <string>
#include <vector>

namespace xue_hua_audio {

// An FlEventChannel wrapper that buffers events until Dart subscribes.
class EventStream {
 public:
  static std::unique_ptr<EventStream> Create(FlBinaryMessenger* messenger,
                                             const std::string& name);

  EventStream(const EventStream&) = delete;
  EventStream& operator=(const EventStream&) = delete;
  ~EventStream();

  // Sends `value` (takes ownership) to Dart, buffering until listened.
  void Send(FlValue* value);
  void SendState(const char* state);
  void SendError(const char* code, const char* message);

 private:
  EventStream() = default;

  static FlMethodErrorResponse* OnListen(FlEventChannel* channel,
                                         FlValue* args,
                                         gpointer user_data);
  static FlMethodErrorResponse* OnCancel(FlEventChannel* channel,
                                         FlValue* args,
                                         gpointer user_data);

  FlEventChannel* channel_ = nullptr;
  bool listening_ = false;
  std::vector<FlValue*> pending_;
};

}  // namespace xue_hua_audio

#endif  // XUE_HUA_AUDIO_LINUX_BRIDGE_EVENT_STREAM_H_
