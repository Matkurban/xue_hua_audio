// Windows implementation of the xue_hua_audio plugin.
// xue_hua_audio 插件的 Windows 实现。
#ifndef FLUTTER_PLUGIN_XUE_HUA_AUDIO_WINDOWS_PLUGIN_H_
#define FLUTTER_PLUGIN_XUE_HUA_AUDIO_WINDOWS_PLUGIN_H_

#include <flutter/plugin_registrar_windows.h>

#include <memory>

#include "bridge/main_thread_dispatcher.h"
#include "handlers/player_api_handler.h"
#include "handlers/recorder_api_handler.h"

namespace xue_hua_audio_windows {

class XueHuaAudioWindowsPlugin : public flutter::Plugin {
 public:
  static void RegisterWithRegistrar(flutter::PluginRegistrarWindows* registrar);

  explicit XueHuaAudioWindowsPlugin(flutter::PluginRegistrarWindows* registrar);
  virtual ~XueHuaAudioWindowsPlugin();

  XueHuaAudioWindowsPlugin(const XueHuaAudioWindowsPlugin&) = delete;
  XueHuaAudioWindowsPlugin& operator=(const XueHuaAudioWindowsPlugin&) = delete;

 private:
  flutter::PluginRegistrarWindows* registrar_;
  std::shared_ptr<MainThreadDispatcher> dispatcher_;
  std::unique_ptr<PlayerApiHandler> player_api_;
  std::unique_ptr<RecorderApiHandler> recorder_api_;
};

}  // namespace xue_hua_audio_windows

#endif  // FLUTTER_PLUGIN_XUE_HUA_AUDIO_WINDOWS_PLUGIN_H_
