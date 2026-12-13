#include "xue_hua_audio_windows_plugin.h"

#include <mfapi.h>

#include "messages.g.h"

namespace xue_hua_audio_windows {

// static
void XueHuaAudioWindowsPlugin::RegisterWithRegistrar(
    flutter::PluginRegistrarWindows* registrar) {
  auto plugin = std::make_unique<XueHuaAudioWindowsPlugin>(registrar);
  registrar->AddPlugin(std::move(plugin));
}

XueHuaAudioWindowsPlugin::XueHuaAudioWindowsPlugin(
    flutter::PluginRegistrarWindows* registrar)
    : registrar_(registrar) {
  MFStartup(MF_VERSION, MFSTARTUP_LITE);
  dispatcher_ = std::make_shared<MainThreadDispatcher>();
  player_api_ =
      std::make_unique<PlayerApiHandler>(registrar->messenger(), dispatcher_);
  recorder_api_ =
      std::make_unique<RecorderApiHandler>(registrar->messenger(), dispatcher_);
  AudioPlayerHostApi::SetUp(registrar->messenger(), player_api_.get());
  AudioRecorderHostApi::SetUp(registrar->messenger(), recorder_api_.get());
}

XueHuaAudioWindowsPlugin::~XueHuaAudioWindowsPlugin() {
  AudioPlayerHostApi::SetUp(registrar_->messenger(), nullptr);
  AudioRecorderHostApi::SetUp(registrar_->messenger(), nullptr);
  if (player_api_) {
    player_api_->DisposeAll();
  }
  if (recorder_api_) {
    recorder_api_->DisposeAll();
  }
  MFShutdown();
}

}  // namespace xue_hua_audio_windows
