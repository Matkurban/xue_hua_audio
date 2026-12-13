#include "handlers/recorder_api_handler.h"

#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <vector>

#include "bridge/audio_endpoint_catalog.h"

namespace xue_hua_audio_windows {

RecorderApiHandler::RecorderApiHandler(
    flutter::BinaryMessenger* messenger,
    std::shared_ptr<MainThreadDispatcher> dispatcher)
    : messenger_(messenger), dispatcher_(std::move(dispatcher)) {}

RecorderApiHandler::~RecorderApiHandler() { DisposeAll(); }

void RecorderApiHandler::DisposeAll() { recorders_.clear(); }

WindowsRecorder* RecorderApiHandler::RecorderOf(int64_t id) {
  const auto it = recorders_.find(id);
  return it == recorders_.end() ? nullptr : it->second.get();
}

ErrorOr<int64_t> RecorderApiHandler::CreateRecorder() {
  const int64_t id = next_recorder_id_++;
  recorders_[id] =
      std::make_unique<WindowsRecorder>(messenger_, dispatcher_, id);
  return id;
}

void RecorderApiHandler::HasPermission(
    std::function<void(ErrorOr<bool> reply)> result) {
  Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
  HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
  if (FAILED(hr)) {
    result(true);
    return;
  }
  Microsoft::WRL::ComPtr<IMMDevice> device;
  hr = enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &device);
  if (FAILED(hr)) {
    result(hr != E_ACCESSDENIED);
    return;
  }
  Microsoft::WRL::ComPtr<IAudioClient> audio_client;
  hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                        reinterpret_cast<void**>(audio_client.GetAddressOf()));
  if (hr == E_ACCESSDENIED) {
    result(false);
    return;
  }
  if (FAILED(hr)) {
    result(true);
    return;
  }
  WAVEFORMATEX* mix_format = nullptr;
  hr = audio_client->GetMixFormat(&mix_format);
  if (FAILED(hr) || mix_format == nullptr) {
    if (mix_format != nullptr) {
      CoTaskMemFree(mix_format);
    }
    result(true);
    return;
  }
  hr = audio_client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 200000, 0,
                                mix_format, nullptr);
  CoTaskMemFree(mix_format);
  result(hr != E_ACCESSDENIED);
}

void RecorderApiHandler::ListInputDevices(
    std::function<void(ErrorOr<flutter::EncodableList> reply)> result) {
  std::vector<AudioDeviceMessage> devices;
  if (!AudioEndpointCatalog::EnumerateEndpoints(eCapture, &devices)) {
    result(FlutterError("recordingFailed", "Failed to enumerate devices"));
    return;
  }
  flutter::EncodableList list;
  for (auto& device : devices) {
    list.push_back(flutter::CustomEncodableValue(device));
  }
  result(list);
}

void RecorderApiHandler::GetInputDevice(
    int64_t recorder_id,
    std::function<void(ErrorOr<std::optional<AudioDeviceMessage>> reply)>
        result) {
  auto* recorder = RecorderOf(recorder_id);
  if (recorder == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No recorder with id " + std::to_string(recorder_id)));
    return;
  }
  const auto& device_id = recorder->InputDeviceId();
  if (!device_id.has_value()) {
    result(ErrorOr<std::optional<AudioDeviceMessage>>(std::nullopt));
    return;
  }
  result(ErrorOr<std::optional<AudioDeviceMessage>>(
      AudioEndpointCatalog::EndpointById(eCapture, device_id.value())));
}

void RecorderApiHandler::SetInputDevice(
    int64_t recorder_id, const std::string* device_id,
    std::function<void(std::optional<FlutterError> reply)> result) {
  auto* recorder = RecorderOf(recorder_id);
  if (recorder == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No recorder with id " + std::to_string(recorder_id)));
    return;
  }
  std::optional<std::string> wanted;
  if (device_id != nullptr && !device_id->empty()) {
    wanted = *device_id;
    if (!AudioEndpointCatalog::EndpointById(eCapture, *device_id).has_value()) {
      result(FlutterError("deviceNotFound",
                          "No input device with id " + *device_id));
      return;
    }
  }
  if (!recorder->SetInputDevice(wanted)) {
    result(FlutterError(
        "invalidState",
        "Cannot switch the input device while recording on Windows"));
    return;
  }
  result(std::nullopt);
}

void RecorderApiHandler::Start(
    int64_t recorder_id, const RecordConfigMessage& config,
    const std::string& path,
    std::function<void(std::optional<FlutterError> reply)> result) {
  auto* recorder = RecorderOf(recorder_id);
  if (recorder == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No recorder with id " + std::to_string(recorder_id)));
    return;
  }
  if (config.encoder() == EncoderMessage::kOpus) {
    result(FlutterError("unsupportedEncoder",
                        "Opus is not supported on Windows"));
    return;
  }
  const auto error = recorder->Start(config, path);
  if (error.has_value()) {
    result(FlutterError(error->code, error->message));
  } else {
    result(std::nullopt);
  }
}

std::optional<FlutterError> RecorderApiHandler::Pause(int64_t recorder_id) {
  auto* recorder = RecorderOf(recorder_id);
  if (recorder == nullptr) {
    return FlutterError("instanceNotFound",
                        "No recorder with id " + std::to_string(recorder_id));
  }
  recorder->Pause();
  return std::nullopt;
}

std::optional<FlutterError> RecorderApiHandler::Resume(int64_t recorder_id) {
  auto* recorder = RecorderOf(recorder_id);
  if (recorder == nullptr) {
    return FlutterError("instanceNotFound",
                        "No recorder with id " + std::to_string(recorder_id));
  }
  recorder->Resume();
  return std::nullopt;
}

void RecorderApiHandler::Stop(
    int64_t recorder_id,
    std::function<void(ErrorOr<std::optional<std::string>> reply)> result) {
  auto* recorder = RecorderOf(recorder_id);
  if (recorder == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No recorder with id " + std::to_string(recorder_id)));
    return;
  }
  result(ErrorOr<std::optional<std::string>>(recorder->Stop()));
}

void RecorderApiHandler::Cancel(
    int64_t recorder_id,
    std::function<void(std::optional<FlutterError> reply)> result) {
  auto* recorder = RecorderOf(recorder_id);
  if (recorder == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No recorder with id " + std::to_string(recorder_id)));
    return;
  }
  recorder->Cancel();
  result(std::nullopt);
}

std::optional<FlutterError> RecorderApiHandler::DisposeRecorder(
    int64_t recorder_id) {
  recorders_.erase(recorder_id);
  return std::nullopt;
}

}  // namespace xue_hua_audio_windows
