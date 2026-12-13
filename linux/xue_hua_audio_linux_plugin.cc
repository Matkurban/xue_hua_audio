#include "xue_hua_audio_linux_plugin_private.h"

#include <flutter_linux/flutter_linux.h>
#include <gst/gst.h>

#include "handlers/player_api_handler.h"
#include "handlers/recorder_api_handler.h"
#include "messages.g.h"

#define XUE_HUA_AUDIO_LINUX_PLUGIN(obj)                                     \
  (G_TYPE_CHECK_INSTANCE_CAST((obj), xue_hua_audio_linux_plugin_get_type(), \
                              XueHuaAudioLinuxPlugin))

struct _XueHuaAudioLinuxPlugin {
  GObject parent_instance;

  FlBinaryMessenger* messenger;
  xue_hua_audio::PlayerApiHandler* player_handler;
  xue_hua_audio::RecorderApiHandler* recorder_handler;
};

G_DEFINE_TYPE(XueHuaAudioLinuxPlugin,
              xue_hua_audio_linux_plugin,
              g_object_get_type())

static void xue_hua_audio_linux_plugin_dispose(GObject* object) {
  auto* self = XUE_HUA_AUDIO_LINUX_PLUGIN(object);
  if (self->messenger != nullptr) {
    xha_messages_audio_player_host_api_set_method_handlers(
        self->messenger, nullptr, nullptr, nullptr, nullptr);
    xha_messages_audio_recorder_host_api_set_method_handlers(
        self->messenger, nullptr, nullptr, nullptr, nullptr);
    g_clear_object(&self->messenger);
  }
  delete self->player_handler;
  self->player_handler = nullptr;
  delete self->recorder_handler;
  self->recorder_handler = nullptr;
  G_OBJECT_CLASS(xue_hua_audio_linux_plugin_parent_class)->dispose(object);
}

static void xue_hua_audio_linux_plugin_class_init(
    XueHuaAudioLinuxPluginClass* klass) {
  G_OBJECT_CLASS(klass)->dispose = xue_hua_audio_linux_plugin_dispose;
}

static void xue_hua_audio_linux_plugin_init(XueHuaAudioLinuxPlugin* self) {
  self->messenger = nullptr;
  self->player_handler = nullptr;
  self->recorder_handler = nullptr;
}

void xue_hua_audio_linux_plugin_register_with_registrar(
    FlPluginRegistrar* registrar) {
  gst_init(nullptr, nullptr);

  XueHuaAudioLinuxPlugin* plugin = XUE_HUA_AUDIO_LINUX_PLUGIN(
      g_object_new(xue_hua_audio_linux_plugin_get_type(), nullptr));
  FlBinaryMessenger* messenger = fl_plugin_registrar_get_messenger(registrar);
  plugin->messenger = FL_BINARY_MESSENGER(g_object_ref(messenger));
  plugin->player_handler = new xue_hua_audio::PlayerApiHandler(messenger);
  plugin->recorder_handler = new xue_hua_audio::RecorderApiHandler(messenger);

  xha_messages_audio_player_host_api_set_method_handlers(
      messenger, nullptr, xue_hua_audio::PlayerApiHandler::VTable(),
      plugin->player_handler, nullptr);
  xha_messages_audio_recorder_host_api_set_method_handlers(
      messenger, nullptr, xue_hua_audio::RecorderApiHandler::VTable(),
      plugin->recorder_handler, nullptr);

  g_object_set_data_full(G_OBJECT(registrar), "xue_hua_audio_linux_plugin",
                         plugin, g_object_unref);
}
