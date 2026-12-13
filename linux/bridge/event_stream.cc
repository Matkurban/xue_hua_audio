#include "bridge/event_stream.h"

namespace xue_hua_audio {

std::unique_ptr<EventStream> EventStream::Create(FlBinaryMessenger* messenger,
                                                 const std::string& name) {
  std::unique_ptr<EventStream> stream(new EventStream());
  g_autoptr(FlStandardMethodCodec) codec = fl_standard_method_codec_new();
  stream->channel_ =
      fl_event_channel_new(messenger, name.c_str(), FL_METHOD_CODEC(codec));
  fl_event_channel_set_stream_handlers(stream->channel_, OnListen, OnCancel,
                                       stream.get(), nullptr);
  return stream;
}

EventStream::~EventStream() {
  listening_ = false;
  for (FlValue* value : pending_) {
    fl_value_unref(value);
  }
  pending_.clear();
  if (channel_ != nullptr) {
    fl_event_channel_set_stream_handlers(channel_, nullptr, nullptr, nullptr,
                                         nullptr);
    g_object_unref(channel_);
    channel_ = nullptr;
  }
}

void EventStream::Send(FlValue* value) {
  if (listening_ && channel_ != nullptr) {
    fl_event_channel_send(channel_, value, nullptr, nullptr);
    fl_value_unref(value);
  } else if (pending_.size() < 128) {
    pending_.push_back(value);
  } else {
    fl_value_unref(value);
  }
}

void EventStream::SendState(const char* state) {
  FlValue* map = fl_value_new_map();
  fl_value_set_string_take(map, "type", fl_value_new_string("state"));
  fl_value_set_string_take(map, "state", fl_value_new_string(state));
  Send(map);
}

void EventStream::SendError(const char* code, const char* message) {
  FlValue* map = fl_value_new_map();
  fl_value_set_string_take(map, "type", fl_value_new_string("error"));
  fl_value_set_string_take(map, "code", fl_value_new_string(code));
  fl_value_set_string_take(map, "message", fl_value_new_string(message));
  Send(map);
}

FlMethodErrorResponse* EventStream::OnListen(FlEventChannel* channel,
                                             FlValue* /*args*/,
                                             gpointer user_data) {
  auto* stream = static_cast<EventStream*>(user_data);
  stream->listening_ = true;
  for (FlValue* value : stream->pending_) {
    fl_event_channel_send(channel, value, nullptr, nullptr);
    fl_value_unref(value);
  }
  stream->pending_.clear();
  return nullptr;
}

FlMethodErrorResponse* EventStream::OnCancel(FlEventChannel* /*channel*/,
                                             FlValue* /*args*/,
                                             gpointer user_data) {
  static_cast<EventStream*>(user_data)->listening_ = false;
  return nullptr;
}

}  // namespace xue_hua_audio
