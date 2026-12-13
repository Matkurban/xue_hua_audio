#include "bridge/audio_endpoint_catalog.h"

#include <functiondiscoverykeys_devpkey.h>
#include <windows.h>
#include <wrl/client.h>

#include <cctype>
#include <cstdio>

using Microsoft::WRL::ComPtr;

namespace xue_hua_audio_windows {

namespace {

bool IsUnreservedUriByte(unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
         (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' ||
         c == '~';
}

std::string EncodePathSegment(const std::string& segment, bool is_drive) {
  if (is_drive) {
    return segment;
  }
  std::string out;
  out.reserve(segment.size());
  for (unsigned char c : segment) {
    if (IsUnreservedUriByte(c)) {
      out.push_back(static_cast<char>(c));
    } else {
      char buf[4];
      std::snprintf(buf, sizeof(buf), "%%%02X", c);
      out.append(buf);
    }
  }
  return out;
}

}  // namespace

std::string AudioEndpointCatalog::WideToUtf8(const std::wstring& wide) {
  if (wide.empty()) {
    return std::string();
  }
  const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(),
                                         static_cast<int>(wide.size()),
                                         nullptr, 0, nullptr, nullptr);
  if (length <= 0) {
    return std::string();
  }
  std::string utf8(static_cast<size_t>(length), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                      utf8.data(), length, nullptr, nullptr);
  return utf8;
}

std::wstring AudioEndpointCatalog::Utf8ToWide(const std::string& utf8) {
  if (utf8.empty()) {
    return std::wstring();
  }
  const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(),
                                         static_cast<int>(utf8.size()),
                                         nullptr, 0);
  if (length <= 0) {
    return std::wstring();
  }
  std::wstring wide(static_cast<size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                      wide.data(), length);
  return wide;
}

std::string AudioEndpointCatalog::FilePathToUri(const std::string& path) {
  std::string normalized = path;
  for (char& ch : normalized) {
    if (ch == '\\') {
      ch = '/';
    }
  }

  // Handle UNC paths (//server/share/...) vs local paths (C:/... or /...).
  std::string result;
  size_t pos = 0;
  if (normalized.size() >= 2 && normalized[0] == '/' && normalized[1] == '/') {
    result = "file://";
    pos = 2;
  } else {
    result = "file:///";
    while (pos < normalized.size() && normalized[pos] == '/') {
      ++pos;
    }
  }

  bool first_segment = true;
  while (pos <= normalized.size()) {
    const size_t next = normalized.find('/', pos);
    const std::string segment =
        next == std::string::npos ? normalized.substr(pos)
                                  : normalized.substr(pos, next - pos);
    const bool is_drive = first_segment && segment.size() == 2 &&
                          std::isalpha(static_cast<unsigned char>(segment[0])) &&
                          segment[1] == ':';
    if (!first_segment) {
      result.push_back('/');
    }
    result.append(EncodePathSegment(segment, is_drive));
    first_segment = false;
    if (next == std::string::npos) {
      break;
    }
    pos = next + 1;
  }
  return result;
}

std::string AudioEndpointCatalog::ResolveSourceUrl(
    const AudioSourceMessage& source) {
  switch (source.type()) {
    case SourceTypeMessage::kUrl:
      return source.uri();
    case SourceTypeMessage::kFile:
      return FilePathToUri(source.uri());
    case SourceTypeMessage::kAsset: {
      wchar_t exe_path[MAX_PATH];
      GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
      std::wstring dir(exe_path);
      const size_t slash = dir.find_last_of(L"\\/");
      if (slash != std::wstring::npos) {
        dir = dir.substr(0, slash);
      }
      const std::string full_path =
          WideToUtf8(dir) + "/data/flutter_assets/" + source.uri();
      return FilePathToUri(full_path);
    }
  }
  return source.uri();
}

bool AudioEndpointCatalog::EnumerateEndpoints(
    EDataFlow flow, std::vector<AudioDeviceMessage>* out) {
  ComPtr<IMMDeviceEnumerator> enumerator;
  HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
  if (FAILED(hr)) {
    return false;
  }
  ComPtr<IMMDeviceCollection> collection;
  hr = enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &collection);
  if (FAILED(hr)) {
    return false;
  }
  UINT count = 0;
  collection->GetCount(&count);
  for (UINT i = 0; i < count; ++i) {
    ComPtr<IMMDevice> device;
    if (FAILED(collection->Item(i, &device))) {
      continue;
    }
    LPWSTR device_id = nullptr;
    if (FAILED(device->GetId(&device_id))) {
      continue;
    }
    std::string id = WideToUtf8(device_id);
    CoTaskMemFree(device_id);

    std::string label = flow == eCapture ? "Microphone" : "Speaker";
    ComPtr<IPropertyStore> properties;
    if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties))) {
      PROPVARIANT value;
      PropVariantInit(&value);
      if (SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &value)) &&
          value.vt == VT_LPWSTR && value.pwszVal != nullptr) {
        label = WideToUtf8(value.pwszVal);
      }
      PropVariantClear(&value);
    }
    out->emplace_back(id, label);
  }
  return true;
}

std::optional<AudioDeviceMessage> AudioEndpointCatalog::EndpointById(
    EDataFlow flow, const std::string& device_id) {
  std::vector<AudioDeviceMessage> devices;
  if (!EnumerateEndpoints(flow, &devices)) {
    return std::nullopt;
  }
  for (auto& device : devices) {
    if (device.id() == device_id) {
      return device;
    }
  }
  return std::nullopt;
}

}  // namespace xue_hua_audio_windows
