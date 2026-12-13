//
//  Generated file. Do not edit.
//

// clang-format off

#include "generated_plugin_registrant.h"

#include <xue_hua_audio/xue_hua_audio_windows_plugin_c_api.h>
#include <xue_hua_file_operations/xue_hua_file_operations_plugin_c_api.h>

void RegisterPlugins(flutter::PluginRegistry* registry) {
  XueHuaAudioWindowsPluginCApiRegisterWithRegistrar(
      registry->GetRegistrarForPlugin("XueHuaAudioWindowsPluginCApi"));
  XueHuaFileOperationsPluginCApiRegisterWithRegistrar(
      registry->GetRegistrarForPlugin("XueHuaFileOperationsPluginCApi"));
}
