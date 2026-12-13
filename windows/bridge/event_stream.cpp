#include "bridge/event_stream.h"

#include <flutter/event_stream_handler_functions.h>
#include <flutter/standard_method_codec.h>

namespace xue_hua_audio_windows {

EventStream::EventStream(flutter::BinaryMessenger* messenger,
                         const std::string& name)
    : channel_(messenger, name,
               &flutter::StandardMethodCodec::GetInstance()) {
  auto handler = std::make_unique<
      flutter::StreamHandlerFunctions<flutter::EncodableValue>>(
      [this](const flutter::EncodableValue* /*arguments*/,
             std::unique_ptr<flutter::EventSink<flutter::EncodableValue>>&&
                 events)
          -> std::unique_ptr<
              flutter::StreamHandlerError<flutter::EncodableValue>> {
        sink_ = std::move(events);
        while (!pending_.empty()) {
          sink_->Success(pending_.front());
          pending_.pop_front();
        }
        return nullptr;
      },
      [this](const flutter::EncodableValue* /*arguments*/)
          -> std::unique_ptr<
              flutter::StreamHandlerError<flutter::EncodableValue>> {
        sink_.reset();
        return nullptr;
      });
  channel_.SetStreamHandler(std::move(handler));
}

EventStream::~EventStream() {
  channel_.SetStreamHandler(nullptr);
  pending_.clear();
}

void EventStream::Send(const flutter::EncodableMap& event) {
  if (sink_) {
    sink_->Success(flutter::EncodableValue(event));
  } else if (pending_.size() < 128) {
    pending_.push_back(flutter::EncodableValue(event));
  }
}

void EventStream::SendState(const std::string& state) {
  Send(flutter::EncodableMap{
      {flutter::EncodableValue("type"), flutter::EncodableValue("state")},
      {flutter::EncodableValue("state"), flutter::EncodableValue(state)},
  });
}

void EventStream::SendError(const std::string& code,
                            const std::string& message) {
  Send(flutter::EncodableMap{
      {flutter::EncodableValue("type"), flutter::EncodableValue("error")},
      {flutter::EncodableValue("code"), flutter::EncodableValue(code)},
      {flutter::EncodableValue("message"), flutter::EncodableValue(message)},
  });
}

}  // namespace xue_hua_audio_windows
