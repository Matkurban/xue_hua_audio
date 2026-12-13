# The Flutter tooling requires that developers have a version of Visual Studio
# installed that includes CMake 3.14 or later. You should not increase this
# version, as doing so will cause the plugin to fail to compile for some
# customers of the plugin.
cmake_minimum_required(VERSION 3.14)

# Project-level configuration.
set(PROJECT_NAME "xue_hua_audio")
project(${PROJECT_NAME} LANGUAGES CXX)

# Explicitly opt in to modern CMake behaviors to avoid warnings with recent
# versions of CMake.
cmake_policy(VERSION 3.14...3.25)

# This value is used when generating builds using this plugin, so it must
# not be changed
set(PLUGIN_NAME "xue_hua_audio_plugin")

# Any new source files that you add to the plugin should be added here.
list(APPEND PLUGIN_SOURCES
  "bridge/audio_endpoint_catalog.cpp"
  "bridge/audio_endpoint_catalog.h"
  "bridge/event_stream.cpp"
  "bridge/event_stream.h"
  "bridge/main_thread_dispatcher.cpp"
  "bridge/main_thread_dispatcher.h"
  "bridge/scoped_com_init.h"
  "handlers/player_api_handler.cpp"
  "handlers/player_api_handler.h"
  "handlers/recorder_api_handler.cpp"
  "handlers/recorder_api_handler.h"
  "messages.g.cpp"
  "messages.g.h"
  "player/media_engine_notify.cpp"
  "player/media_engine_notify.h"
  "player/player_route_result.h"
  "player/windows_player.cpp"
  "player/windows_player.h"
  "recorder/recorder_start_error.h"
  "recorder/windows_recorder.cpp"
  "recorder/windows_recorder.h"
  "recorder/writer/aac_file_writer.cpp"
  "recorder/writer/aac_file_writer.h"
  "recorder/writer/pcm_file_writer.h"
  "recorder/writer/wav_file_writer.cpp"
  "recorder/writer/wav_file_writer.h"
  "xue_hua_audio_windows_plugin.cpp"
  "xue_hua_audio_windows_plugin.h"
)

# Define the plugin library target. Its name must not be changed (see comment
# on PLUGIN_NAME above).
add_library(${PLUGIN_NAME} SHARED
  "include/xue_hua_audio/xue_hua_audio_windows_plugin_c_api.h"
  "xue_hua_audio_windows_plugin_c_api.cpp"
  ${PLUGIN_SOURCES}
)

# Apply a standard set of build settings that are configured in the
# application-level CMakeLists.txt. This can be removed for plugins that want
# full control over build settings.
apply_standard_settings(${PLUGIN_NAME})

# Sources contain UTF-8 comments; tell MSVC not to guess the ANSI code page.
# 源码含 UTF-8 中文注释，需显式告知 MSVC 不要按系统 ANSI 代码页解析。
if(MSVC)
  target_compile_options(${PLUGIN_NAME} PRIVATE "/utf-8")
endif()

# Symbols are hidden by default to reduce the chance of accidental conflicts
# between plugins. This should not be removed; any symbols that should be
# exported should be explicitly exported with the FLUTTER_PLUGIN_EXPORT macro.
set_target_properties(${PLUGIN_NAME} PROPERTIES
  CXX_VISIBILITY_PRESET hidden)
target_compile_definitions(${PLUGIN_NAME} PRIVATE FLUTTER_PLUGIN_IMPL)

# Source include directories and library dependencies. Add any plugin-specific
# dependencies here.
target_include_directories(${PLUGIN_NAME}
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
  INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(${PLUGIN_NAME} PRIVATE flutter flutter_wrapper_plugin)
# Media Foundation (playback + AAC encoding) and WASAPI/COM helpers.
# Media Foundation（播放 + AAC 编码）与 WASAPI/COM 所需系统库。
target_link_libraries(${PLUGIN_NAME} PRIVATE
  mfplat mfreadwrite mfuuid ole32 propsys runtimeobject)

# List of absolute paths to libraries that should be bundled with the plugin.
# This list could contain prebuilt libraries, or libraries created by an
# external build triggered from this build file.
set(xue_hua_audio_bundled_libraries
  ""
  PARENT_SCOPE
)
