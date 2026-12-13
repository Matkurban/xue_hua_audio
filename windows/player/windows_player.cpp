#include "player/windows_player.h"

#include <mferror.h>

#include <algorithm>
#include <cmath>

#include "bridge/audio_endpoint_catalog.h"

namespace xue_hua_audio_windows {

WindowsPlayer::WindowsPlayer(flutter::BinaryMessenger* messenger,
                             std::shared_ptr<MainThreadDispatcher> dispatcher,
                             int64_t id)
    : dispatcher_(std::move(dispatcher)) {
  events_ = std::make_unique<EventStream>(
      messenger, "xue_hua_audio/player_events_" + std::to_string(id));

  Microsoft::WRL::ComPtr<IMFMediaEngineClassFactory> factory;
  HRESULT hr =
      CoCreateInstance(CLSID_MFMediaEngineClassFactory, nullptr,
                       CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
  if (FAILED(hr)) {
    events_->SendError("playbackFailed", "Failed to create media engine factory");
    return;
  }

  notify_ = Microsoft::WRL::Make<MediaEngineNotify>();
  notify_->Init(this, dispatcher_);

  Microsoft::WRL::ComPtr<IMFAttributes> attributes;
  hr = MFCreateAttributes(&attributes, 1);
  if (FAILED(hr) || !attributes) {
    events_->SendError("playbackFailed",
                       "Failed to create media engine attributes");
    return;
  }
  hr = attributes->SetUnknown(MF_MEDIA_ENGINE_CALLBACK, notify_.Get());
  if (FAILED(hr)) {
    events_->SendError("playbackFailed",
                       "Failed to configure media engine callback");
    return;
  }

  hr = factory->CreateInstance(MF_MEDIA_ENGINE_AUDIOONLY, attributes.Get(),
                               &engine_);
  if (FAILED(hr)) {
    events_->SendError("playbackFailed", "Failed to create media engine");
    engine_.Reset();
  }
}

WindowsPlayer::~WindowsPlayer() {
  if (notify_) {
    notify_->Detach();
  }
  if (pending_load_) {
    auto load = std::move(pending_load_);
    pending_load_ = nullptr;
    load(std::nullopt, "Player was disposed");
  }
  if (pending_seek_) {
    auto done = std::move(pending_seek_);
    pending_seek_ = nullptr;
    done();
  }
  if (engine_) {
    engine_->Shutdown();
  }
}

void WindowsPlayer::EmitState(const std::string& state) {
  if (state == last_state_) {
    return;
  }
  last_state_ = state;
  events_->SendState(state);
}

void WindowsPlayer::EmitDuration(std::optional<int64_t> duration_ms) {
  if (reported_duration_.has_value() && *reported_duration_ == duration_ms) {
    return;
  }
  reported_duration_ = duration_ms;
  events_->Send(flutter::EncodableMap{
      {flutter::EncodableValue("type"), flutter::EncodableValue("duration")},
      {flutter::EncodableValue("durationMs"),
       duration_ms.has_value() ? flutter::EncodableValue(duration_ms.value())
                               : flutter::EncodableValue()},
  });
}

void WindowsPlayer::SetSource(const std::string& url, LoadCallback callback) {
  if (!engine_) {
    callback(std::nullopt, "Media engine is not available");
    return;
  }
  if (pending_load_) {
    auto previous = std::move(pending_load_);
    pending_load_ = nullptr;
    previous(std::nullopt, "Replaced by a newer setSource call");
  }
  if (pending_seek_) {
    auto previous_seek = std::move(pending_seek_);
    pending_seek_ = nullptr;
    previous_seek();
  }

  ++source_generation_;
  if (notify_) {
    notify_->SetGeneration(source_generation_);
  }

  pending_load_ = std::move(callback);
  reported_duration_.reset();
  started_once_ = false;
  stopped_by_user_ = false;
  last_state_.clear();
  EmitState("loading");

  const std::wstring wide_url = AudioEndpointCatalog::Utf8ToWide(url);
  BSTR bstr = SysAllocString(wide_url.c_str());
  const HRESULT hr = engine_->SetSource(bstr);
  SysFreeString(bstr);
  if (FAILED(hr)) {
    auto load = std::move(pending_load_);
    pending_load_ = nullptr;
    load(std::nullopt, "Failed to set source");
  }
}

void WindowsPlayer::OnEngineEvent(uint64_t generation, DWORD event,
                                  DWORD_PTR param1, DWORD param2) {
  if (generation != source_generation_) {
    return;
  }
  switch (event) {
    case MF_MEDIA_ENGINE_EVENT_LOADEDMETADATA: {
      if (pending_load_) {
        auto load = std::move(pending_load_);
        pending_load_ = nullptr;
        const auto duration = Duration();
        EmitDuration(duration);
        EmitState("ready");
        load(duration, std::nullopt);
      }
      break;
    }
    case MF_MEDIA_ENGINE_EVENT_PLAYING:
      started_once_ = true;
      EmitState("playing");
      break;
    case MF_MEDIA_ENGINE_EVENT_WAITING:
      EmitState("loading");
      break;
    case MF_MEDIA_ENGINE_EVENT_PAUSE:
      if (engine_ && !engine_->IsEnded()) {
        EmitState(stopped_by_user_ ? "stopped"
                                   : (started_once_ ? "paused" : "ready"));
      }
      break;
    case MF_MEDIA_ENGINE_EVENT_DURATIONCHANGE: {
      const auto duration = Duration();
      if (duration.has_value() && !pending_load_) {
        EmitDuration(duration);
      }
      break;
    }
    case MF_MEDIA_ENGINE_EVENT_ENDED: {
      auto duration = Duration();
      const int64_t position = Position();
      if (!duration.has_value() || position > duration.value()) {
        duration = position;
      }
      EmitDuration(duration);
      EmitState("completed");
      break;
    }
    case MF_MEDIA_ENGINE_EVENT_SEEKED:
      if (pending_seek_) {
        auto done = std::move(pending_seek_);
        pending_seek_ = nullptr;
        done();
      }
      break;
    case MF_MEDIA_ENGINE_EVENT_ERROR: {
      const std::string message =
          "Media engine error " + std::to_string(param1) + " (hr=" +
          std::to_string(param2) + ")";
      if (pending_seek_) {
        auto done = std::move(pending_seek_);
        pending_seek_ = nullptr;
        done();
      }
      if (pending_load_) {
        auto load = std::move(pending_load_);
        pending_load_ = nullptr;
        load(std::nullopt, message);
      } else {
        events_->SendError("playbackFailed", message);
        EmitState("error");
      }
      break;
    }
    default:
      break;
  }
}

void WindowsPlayer::Play() {
  if (!engine_) {
    return;
  }
  stopped_by_user_ = false;
  if (engine_->IsEnded()) {
    engine_->SetCurrentTime(0);
    last_state_.clear();
  }
  engine_->SetPlaybackRate(speed_);
  engine_->Play();
}

void WindowsPlayer::Pause() {
  if (engine_) {
    engine_->Pause();
  }
}

void WindowsPlayer::Stop() {
  if (!engine_) {
    return;
  }
  stopped_by_user_ = true;
  engine_->Pause();
  engine_->SetCurrentTime(0);
  EmitState("stopped");
}

void WindowsPlayer::SeekTo(int64_t position_ms, std::function<void()> done) {
  if (!engine_) {
    done();
    return;
  }
  if (pending_seek_) {
    auto previous = std::move(pending_seek_);
    pending_seek_ = nullptr;
    previous();
  }
  const int64_t clamped_ms = position_ms < 0 ? 0 : position_ms;
  const double target_seconds = clamped_ms / 1000.0;
  const USHORT ready_state = engine_->GetReadyState();
  const double current_seconds = engine_->GetCurrentTime();
  const bool no_source = ready_state == MF_MEDIA_ENGINE_READY_HAVE_NOTHING;
  const bool same_position =
      !std::isnan(current_seconds) &&
      std::abs(target_seconds - current_seconds) < 0.001;

  if (no_source || same_position) {
    if (last_state_ == "completed") {
      last_state_.clear();
      EmitState("ready");
    }
    done();
    return;
  }

  pending_seek_ = std::move(done);
  if (FAILED(engine_->SetCurrentTime(target_seconds))) {
    auto pending = std::move(pending_seek_);
    pending_seek_ = nullptr;
    pending();
    return;
  }
  if (last_state_ == "completed") {
    last_state_.clear();
    EmitState("ready");
  }
}

void WindowsPlayer::SetVolume(double volume) {
  if (engine_) {
    engine_->SetVolume(std::clamp(volume, 0.0, 1.0));
  }
}

void WindowsPlayer::SetSpeed(double speed) {
  if (!std::isfinite(speed) || speed <= 0.0) {
    return;
  }
  speed_ = speed;
  if (engine_) {
    engine_->SetPlaybackRate(speed);
  }
}

void WindowsPlayer::SetLooping(bool looping) {
  if (engine_) {
    engine_->SetLoop(looping ? TRUE : FALSE);
  }
}

int64_t WindowsPlayer::Position() {
  if (!engine_) {
    return 0;
  }
  const double seconds = engine_->GetCurrentTime();
  if (std::isnan(seconds) || seconds < 0) {
    return 0;
  }
  return static_cast<int64_t>(seconds * 1000.0);
}

PlayerRouteResult WindowsPlayer::SetOutputDevice(
    const std::optional<std::string>& device_id) {
  if (!engine_) {
    return PlayerRouteResult::kFailed;
  }
  Microsoft::WRL::ComPtr<IMFMediaEngineAudioEndpointId> endpoint;
  if (FAILED(engine_.As(&endpoint))) {
    return PlayerRouteResult::kUnsupported;
  }
  HRESULT hr;
  if (device_id.has_value()) {
    const std::wstring wide =
        AudioEndpointCatalog::Utf8ToWide(device_id.value());
    hr = endpoint->SetAudioEndpointId(wide.c_str());
  } else {
    hr = endpoint->SetAudioEndpointId(nullptr);
  }
  if (FAILED(hr)) {
    return PlayerRouteResult::kFailed;
  }
  output_device_id_ = device_id;
  return PlayerRouteResult::kOk;
}

std::optional<int64_t> WindowsPlayer::Duration() {
  if (!engine_) {
    return std::nullopt;
  }
  const double seconds = engine_->GetDuration();
  if (std::isnan(seconds) || std::isinf(seconds) || seconds <= 0) {
    return std::nullopt;
  }
  return static_cast<int64_t>(seconds * 1000.0);
}

}  // namespace xue_hua_audio_windows
