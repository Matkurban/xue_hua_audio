#include "bridge/audio_device_monitor.h"

#include "messages.g.h"

namespace xue_hua_audio {

namespace {

template <typename Callback>
void ForEachAudioDevice(const char* device_class, Callback callback) {
  GstDeviceMonitor* monitor = gst_device_monitor_new();
  gst_device_monitor_add_filter(monitor, device_class, nullptr);
  gst_device_monitor_start(monitor);
  GList* devices = gst_device_monitor_get_devices(monitor);
  for (GList* item = devices; item != nullptr; item = item->next) {
    callback(GST_DEVICE(item->data));
  }
  g_list_free_full(devices, gst_object_unref);
  gst_device_monitor_stop(monitor);
  gst_object_unref(monitor);
}

}  // namespace

FlValue* AudioDeviceMonitor::ListDevices(const char* device_class) {
  FlValue* list = fl_value_new_list();
  ForEachAudioDevice(device_class, [list](GstDevice* device) {
    g_autofree gchar* name = gst_device_get_display_name(device);
    if (name == nullptr) {
      return;
    }
    g_autoptr(XhaMessagesAudioDeviceMessage) message =
        xha_messages_audio_device_message_new(name, name);
    fl_value_append_take(
        list, fl_value_new_custom_object(
                  xha_messages_audio_device_message_type_id,
                  G_OBJECT(message)));
  });
  return list;
}

GstDevice* AudioDeviceMonitor::FindDevice(const char* device_class,
                                          const std::string& id) {
  GstDevice* found = nullptr;
  ForEachAudioDevice(device_class, [&](GstDevice* device) {
    if (found != nullptr) {
      return;
    }
    g_autofree gchar* name = gst_device_get_display_name(device);
    if (name != nullptr && id == name) {
      found = GST_DEVICE(gst_object_ref(device));
    }
  });
  return found;
}

}  // namespace xue_hua_audio
