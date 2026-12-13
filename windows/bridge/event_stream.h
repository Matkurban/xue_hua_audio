// An EventChannel wrapper that buffers events until Dart subscribes.
// 在 Dart 订阅前缓冲事件的 EventChannel 封装。
#ifndef XUE_HUA_AUDIO_WINDOWS_BRIDGE_EVENT_STREAM_H_
#define XUE_HUA_AUDIO_WINDOWS_BRIDGE_EVENT_STREAM_H_

#include <flutter/binary_messenger.h>
#include <flutter/encodable_value.h>
#include <flutter/event_channel.h>
#include <flutter/event_sink.h>

#include <deque>
#include <memory>
#include <string>

namespace xue_hua_audio_windows {

class EventStream {
 public:
  EventStream(flutter::BinaryMessenger* messenger, const std::string& name);
  ~EventStream();

  EventStream(const EventStream&) = delete;
  EventStream& operator=(const EventStream&) = delete;

  void Send(const flutter::EncodableMap& event);
  void SendState(const std::string& state);
  void SendError(const std::string& code, const std::string& message);

 private:
  flutter::EventChannel<flutter::EncodableValue> channel_;
  std::unique_ptr<flutter::EventSink<flutter::EncodableValue>> sink_;
  std::deque<flutter::EncodableValue> pending_;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_BRIDGE_EVENT_STREAM_H_
