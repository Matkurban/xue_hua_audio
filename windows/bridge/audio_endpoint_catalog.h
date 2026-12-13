// Audio endpoint enumeration, UTF-8/Wide conversion, and RFC 3986 file URI helpers.
// 音频端点枚举、UTF-8/宽字符转换与 RFC 3986 file URI 编码工具。
#ifndef XUE_HUA_AUDIO_WINDOWS_BRIDGE_AUDIO_ENDPOINT_CATALOG_H_
#define XUE_HUA_AUDIO_WINDOWS_BRIDGE_AUDIO_ENDPOINT_CATALOG_H_

#include <mmdeviceapi.h>

#include <optional>
#include <string>
#include <vector>

#include "messages.g.h"

namespace xue_hua_audio_windows {

class AudioEndpointCatalog {
 public:
  static std::string WideToUtf8(const std::wstring& wide);
  static std::wstring Utf8ToWide(const std::string& utf8);

  // Encodes a local Windows path into a valid RFC 3986 file:/// URI.
  static std::string FilePathToUri(const std::string& path);

  // Resolves an AudioSourceMessage into a Media Foundation compatible URL.
  static std::string ResolveSourceUrl(const AudioSourceMessage& source);

  // Enumerates active audio endpoints of the given flow (eRender/eCapture).
  static bool EnumerateEndpoints(EDataFlow flow,
                                 std::vector<AudioDeviceMessage>* out);

  // Finds one endpoint message by id.
  static std::optional<AudioDeviceMessage> EndpointById(
      EDataFlow flow, const std::string& device_id);
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_BRIDGE_AUDIO_ENDPOINT_CATALOG_H_
