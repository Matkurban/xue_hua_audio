#ifndef XUE_HUA_AUDIO_LINUX_BRIDGE_AUDIO_DEVICE_MONITOR_H_
#define XUE_HUA_AUDIO_LINUX_BRIDGE_AUDIO_DEVICE_MONITOR_H_

#include <flutter_linux/flutter_linux.h>
#include <gst/gst.h>

#include <string>

namespace xue_hua_audio {

// Enumerates and looks up GStreamer audio input/output devices.
class AudioDeviceMonitor {
 public:
  AudioDeviceMonitor() = delete;

  // Builds a Pigeon device list for `device_class` ("Audio/Source" or
  // "Audio/Sink"). The display name doubles as the id.
  static FlValue* ListDevices(const char* device_class);

  // Finds a device by its id (display name); returns a new ref or nullptr.
  static GstDevice* FindDevice(const char* device_class,
                               const std::string& id);
};

}  // namespace xue_hua_audio

#endif  // XUE_HUA_AUDIO_LINUX_BRIDGE_AUDIO_DEVICE_MONITOR_H_
