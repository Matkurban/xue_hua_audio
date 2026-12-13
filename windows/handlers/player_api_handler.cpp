#include "handlers/player_api_handler.h"

#include <cmath>
#include <vector>

#include "bridge/audio_endpoint_catalog.h"
#include "player/player_route_result.h"

namespace xue_hua_audio_windows {

PlayerApiHandler::PlayerApiHandler(
    flutter::BinaryMessenger* messenger,
    std::shared_ptr<MainThreadDispatcher> dispatcher)
    : messenger_(messenger), dispatcher_(std::move(dispatcher)) {}

PlayerApiHandler::~PlayerApiHandler() { DisposeAll(); }

void PlayerApiHandler::DisposeAll() { players_.clear(); }

WindowsPlayer* PlayerApiHandler::PlayerOf(int64_t id) {
  const auto it = players_.find(id);
  return it == players_.end() ? nullptr : it->second.get();
}

ErrorOr<int64_t> PlayerApiHandler::CreatePlayer() {
  const int64_t id = next_player_id_++;
  players_[id] = std::make_unique<WindowsPlayer>(messenger_, dispatcher_, id);
  return id;
}

void PlayerApiHandler::SetSource(
    int64_t player_id, const AudioSourceMessage& source,
    std::function<void(ErrorOr<std::optional<int64_t>> reply)> result) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id)));
    return;
  }
  player->SetSource(
      AudioEndpointCatalog::ResolveSourceUrl(source),
      [result](std::optional<int64_t> duration_ms,
               const std::optional<std::string>& error) {
        if (error.has_value()) {
          result(FlutterError("sourceLoadFailed", error.value()));
        } else {
          result(ErrorOr<std::optional<int64_t>>(duration_ms));
        }
      });
}

std::optional<FlutterError> PlayerApiHandler::Play(int64_t player_id) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    return FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id));
  }
  player->Play();
  return std::nullopt;
}

std::optional<FlutterError> PlayerApiHandler::Pause(int64_t player_id) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    return FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id));
  }
  player->Pause();
  return std::nullopt;
}

std::optional<FlutterError> PlayerApiHandler::Stop(int64_t player_id) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    return FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id));
  }
  player->Stop();
  return std::nullopt;
}

void PlayerApiHandler::SeekTo(
    int64_t player_id, int64_t position_ms,
    std::function<void(std::optional<FlutterError> reply)> result) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id)));
    return;
  }
  player->SeekTo(position_ms, [result]() { result(std::nullopt); });
}

std::optional<FlutterError> PlayerApiHandler::SetVolume(int64_t player_id,
                                                        double volume) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    return FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id));
  }
  player->SetVolume(volume);
  return std::nullopt;
}

std::optional<FlutterError> PlayerApiHandler::SetSpeed(int64_t player_id,
                                                       double speed) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    return FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id));
  }
  if (!std::isfinite(speed) || speed <= 0.0) {
    return FlutterError("invalidArgument", "speed must be finite and > 0");
  }
  player->SetSpeed(speed);
  return std::nullopt;
}

std::optional<FlutterError> PlayerApiHandler::SetLooping(int64_t player_id,
                                                         bool looping) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    return FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id));
  }
  player->SetLooping(looping);
  return std::nullopt;
}

ErrorOr<int64_t> PlayerApiHandler::GetPosition(int64_t player_id) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    return FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id));
  }
  return player->Position();
}

ErrorOr<std::optional<int64_t>> PlayerApiHandler::GetDuration(
    int64_t player_id) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    return FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id));
  }
  return ErrorOr<std::optional<int64_t>>(player->Duration());
}

void PlayerApiHandler::ListOutputDevices(
    std::function<void(ErrorOr<flutter::EncodableList> reply)> result) {
  std::vector<AudioDeviceMessage> devices;
  if (!AudioEndpointCatalog::EnumerateEndpoints(eRender, &devices)) {
    result(FlutterError("playbackFailed", "Failed to enumerate devices"));
    return;
  }
  flutter::EncodableList list;
  for (auto& device : devices) {
    list.push_back(flutter::CustomEncodableValue(device));
  }
  result(list);
}

void PlayerApiHandler::GetOutputDevice(
    int64_t player_id,
    std::function<void(ErrorOr<std::optional<AudioDeviceMessage>> reply)>
        result) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id)));
    return;
  }
  const auto& device_id = player->OutputDeviceId();
  if (!device_id.has_value()) {
    result(ErrorOr<std::optional<AudioDeviceMessage>>(std::nullopt));
    return;
  }
  result(ErrorOr<std::optional<AudioDeviceMessage>>(
      AudioEndpointCatalog::EndpointById(eRender, device_id.value())));
}

void PlayerApiHandler::SetOutputDevice(
    int64_t player_id, const std::string* device_id,
    std::function<void(std::optional<FlutterError> reply)> result) {
  auto* player = PlayerOf(player_id);
  if (player == nullptr) {
    result(FlutterError("instanceNotFound",
                        "No player with id " + std::to_string(player_id)));
    return;
  }
  std::optional<std::string> wanted;
  if (device_id != nullptr && !device_id->empty()) {
    wanted = *device_id;
    if (!AudioEndpointCatalog::EndpointById(eRender, *device_id).has_value()) {
      result(FlutterError("deviceNotFound",
                          "No output device with id " + *device_id));
      return;
    }
  }
  switch (player->SetOutputDevice(wanted)) {
    case PlayerRouteResult::kOk:
      result(std::nullopt);
      break;
    case PlayerRouteResult::kUnsupported:
      result(FlutterError(
          "unsupported",
          "Output device selection requires Windows 10 1703 or newer"));
      break;
    case PlayerRouteResult::kFailed:
      result(FlutterError("playbackFailed", "Failed to set output device"));
      break;
  }
}

std::optional<FlutterError> PlayerApiHandler::DisposePlayer(int64_t player_id) {
  players_.erase(player_id);
  return std::nullopt;
}

}  // namespace xue_hua_audio_windows
