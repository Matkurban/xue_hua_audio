#include "recorder/windows_recorder.h"

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <windows.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <vector>

#include "bridge/audio_endpoint_catalog.h"
#include "bridge/scoped_com_init.h"
#include "recorder/writer/aac_file_writer.h"
#include "recorder/writer/wav_file_writer.h"

using Microsoft::WRL::ComPtr;

namespace xue_hua_audio_windows {

WindowsRecorder::WindowsRecorder(
    flutter::BinaryMessenger* messenger,
    std::shared_ptr<MainThreadDispatcher> dispatcher, int64_t id)
    : dispatcher_(std::move(dispatcher)) {
  events_ = std::make_unique<EventStream>(
      messenger, "xue_hua_audio/recorder_events_" + std::to_string(id));
}

WindowsRecorder::~WindowsRecorder() {
  StopThread();
  if (recorded_ && !output_path_.empty()) {
    DeleteFileW(AudioEndpointCatalog::Utf8ToWide(output_path_).c_str());
    recorded_ = false;
    output_path_.clear();
  }
}

void WindowsRecorder::EmitState(const std::string& state) {
  events_->SendState(state);
}

std::optional<RecorderStartError> WindowsRecorder::Start(
    const RecordConfigMessage& config, const std::string& path) {
  if (running_) {
    return RecorderStartError{"invalidState", "Recorder is already recording"};
  }
  if (config.encoder() == EncoderMessage::kOpus) {
    return RecorderStartError{"unsupportedEncoder",
                              "Opus is not supported on Windows"};
  }
  if (path.empty()) {
    return RecorderStartError{"recordingFailed", "Output path cannot be empty"};
  }

  const std::filesystem::path parent =
      std::filesystem::path(AudioEndpointCatalog::Utf8ToWide(path))
          .parent_path();
  if (!parent.empty()) {
    std::error_code ec;
    std::filesystem::create_directories(parent, ec);
    if (ec) {
      const std::string code = (ec == std::errc::permission_denied)
                                   ? "permissionDenied"
                                   : "recordingFailed";
      return RecorderStartError{
          code, "Cannot create output directory: " + ec.message()};
    }
  }

  sample_rate_ = static_cast<int>(config.sample_rate());
  channels_ = static_cast<int>(config.num_channels());
  if (channels_ < 1 || channels_ > 2) {
    channels_ = 1;
  }
  int bit_rate = static_cast<int>(config.bit_rate());
  if (config.encoder() == EncoderMessage::kAacLc) {
    if (sample_rate_ != 44100 && sample_rate_ != 48000) {
      sample_rate_ = sample_rate_ > 44100 ? 48000 : 44100;
    }
    const int rates[] = {96000, 128000, 160000, 192000};
    int best = rates[0];
    for (int rate : rates) {
      if (std::abs(rate - bit_rate) < std::abs(best - bit_rate)) {
        best = rate;
      }
    }
    bit_rate = best;
  }

  ComPtr<IMMDeviceEnumerator> enumerator;
  HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
  if (FAILED(hr)) {
    return RecorderStartError{"recordingFailed",
                              "Failed to create device enumerator"};
  }
  std::optional<std::string> wanted_device_id = preferred_device_id_;
  if (config.device_id() != nullptr && !config.device_id()->empty()) {
    wanted_device_id = *config.device_id();
  }
  ComPtr<IMMDevice> device;
  const bool explicit_device =
      wanted_device_id.has_value() && !wanted_device_id->empty();
  if (explicit_device) {
    hr = enumerator->GetDevice(
        AudioEndpointCatalog::Utf8ToWide(*wanted_device_id).c_str(), &device);
  } else {
    hr = enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &device);
  }
  if (FAILED(hr)) {
    if (hr == E_ACCESSDENIED) {
      return RecorderStartError{"permissionDenied",
                                "Microphone access denied by Windows privacy "
                                "settings"};
    }
    return RecorderStartError{
        explicit_device ? "deviceNotFound" : "recordingFailed",
        "Audio input device not found"};
  }

  ComPtr<IAudioClient> audio_client;
  hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                        reinterpret_cast<void**>(audio_client.GetAddressOf()));
  if (FAILED(hr)) {
    return RecorderStartError{
        hr == E_ACCESSDENIED ? "permissionDenied" : "recordingFailed",
        hr == E_ACCESSDENIED
            ? "Microphone access denied by Windows privacy settings"
            : "Failed to activate the audio client"};
  }

  WAVEFORMATEX format = {};
  format.wFormatTag = WAVE_FORMAT_PCM;
  format.nChannels = static_cast<WORD>(channels_);
  format.nSamplesPerSec = static_cast<DWORD>(sample_rate_);
  format.wBitsPerSample = 16;
  format.nBlockAlign = format.nChannels * format.wBitsPerSample / 8;
  format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;

  constexpr REFERENCE_TIME kBufferDuration = 2'000'000;  // 200 ms
  hr = audio_client->Initialize(
      AUDCLNT_SHAREMODE_SHARED,
      AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
          AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
      kBufferDuration, 0, &format, nullptr);
  if (FAILED(hr)) {
    return RecorderStartError{
        hr == E_ACCESSDENIED ? "permissionDenied" : "recordingFailed",
        hr == E_ACCESSDENIED
            ? "Microphone access denied by Windows privacy settings"
            : "Failed to initialize the audio client (hr=" +
                  std::to_string(hr) + ")"};
  }

  ComPtr<IAudioCaptureClient> capture_client;
  hr = audio_client->GetService(IID_PPV_ARGS(&capture_client));
  if (FAILED(hr)) {
    return RecorderStartError{"recordingFailed",
                              "Failed to get the capture client"};
  }

  if (config.encoder() == EncoderMessage::kWav) {
    auto writer = std::make_unique<WavFileWriter>(path, sample_rate_, channels_);
    if (!writer->IsOpen()) {
      const DWORD err = GetLastError();
      return RecorderStartError{
          err == ERROR_ACCESS_DENIED ? "permissionDenied" : "recordingFailed",
          "Cannot open output file: " + path};
    }
    writer_ = std::move(writer);
  } else {
    auto writer = std::make_unique<AacFileWriter>(path, sample_rate_, channels_,
                                                  bit_rate);
    if (!writer->IsOpen()) {
      const DWORD err = GetLastError();
      return RecorderStartError{
          err == ERROR_ACCESS_DENIED ? "permissionDenied" : "recordingFailed",
          "Cannot create the AAC sink writer for: " + path};
    }
    writer_ = std::move(writer);
  }

  hr = audio_client->Start();
  if (FAILED(hr)) {
    writer_->Finish();
    writer_.reset();
    DeleteFileW(AudioEndpointCatalog::Utf8ToWide(path).c_str());
    return RecorderStartError{
        hr == E_ACCESSDENIED ? "permissionDenied" : "recordingFailed",
        hr == E_ACCESSDENIED
            ? "Microphone access denied by Windows privacy settings"
            : "Failed to start audio capture"};
  }

  audio_client_ = audio_client.Detach();
  capture_client_ = capture_client.Detach();
  output_path_ = path;
  max_db_ = -160.0;
  recorded_ = true;
  running_ = true;
  paused_ = false;

  const int64_t interval = config.amplitude_interval_ms();
  thread_ = std::thread([this, interval]() { CaptureLoop(interval); });

  EmitState("recording");
  return std::nullopt;
}

void WindowsRecorder::CaptureLoop(int64_t amplitude_interval_ms) {
  ScopedComInit com_init(COINIT_MULTITHREADED);
  auto* capture = static_cast<IAudioCaptureClient*>(capture_client_);
  ULONGLONG last_emit = GetTickCount64();
  std::vector<BYTE> silence;
  int interval_peak = 0;
  const std::weak_ptr<int> alive = alive_;
  std::optional<std::string> failure;

  while (running_) {
    UINT32 packet_frames = 0;
    const HRESULT next_hr = capture->GetNextPacketSize(&packet_frames);
    if (FAILED(next_hr)) {
      if (running_) {
        failure = "Audio capture device error (hr=" + std::to_string(next_hr) +
                  ")";
      }
      break;
    }
    if (packet_frames == 0) {
      Sleep(10);
      continue;
    }

    BYTE* data = nullptr;
    UINT32 frames = 0;
    DWORD flags = 0;
    const HRESULT get_hr =
        capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
    if (FAILED(get_hr)) {
      if (running_) {
        failure =
            "Failed to read audio capture buffer (hr=" + std::to_string(get_hr) +
            ")";
      }
      break;
    }
    const size_t byte_count = static_cast<size_t>(frames) * channels_ * 2;
    bool write_ok = true;

    if (!paused_ && byte_count > 0) {
      const BYTE* pcm = data;
      if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
        silence.assign(byte_count, 0);
        pcm = silence.data();
      }
      write_ok = writer_->Write(pcm, byte_count);

      if (write_ok) {
        const int16_t* samples = reinterpret_cast<const int16_t*>(pcm);
        const size_t sample_count = byte_count / 2;
        for (size_t i = 0; i < sample_count; ++i) {
          const int magnitude = std::abs(static_cast<int>(samples[i]));
          if (magnitude > interval_peak) {
            interval_peak = magnitude;
          }
        }
        const int peak = (std::min)(interval_peak, 32767);
        const ULONGLONG now = GetTickCount64();
        if (now - last_emit >= static_cast<ULONGLONG>(amplitude_interval_ms)) {
          last_emit = now;
          interval_peak = 0;
          const double db =
              peak == 0 ? -160.0 : 20.0 * std::log10(peak / 32767.0);
          if (db > max_db_) {
            max_db_ = db;
          }
          const double current_max = max_db_;
          dispatcher_->Post([this, alive, db, current_max]() {
            if (alive.expired()) {
              return;
            }
            events_->Send(flutter::EncodableMap{
                {flutter::EncodableValue("type"),
                 flutter::EncodableValue("amplitude")},
                {flutter::EncodableValue("current"),
                 flutter::EncodableValue(db)},
                {flutter::EncodableValue("max"),
                 flutter::EncodableValue(current_max)},
            });
          });
        }
      }
    }
    capture->ReleaseBuffer(frames);
    if (!write_ok) {
      failure = "Failed to write captured audio data";
      break;
    }
  }

  if (failure.has_value()) {
    running_ = false;
    const std::string error_message = failure.value();
    dispatcher_->Post([this, alive, error_message]() {
      if (alive.expired()) {
        return;
      }
      events_->SendError("recordingFailed", error_message);
      EmitState("error");
    });
  }
}

void WindowsRecorder::StopThread() {
  if (running_) {
    running_ = false;
    if (thread_.joinable()) {
      thread_.join();
    }
  } else if (thread_.joinable()) {
    thread_.join();
  }
  if (audio_client_ != nullptr) {
    auto* client = static_cast<IAudioClient*>(audio_client_);
    client->Stop();
    client->Release();
    audio_client_ = nullptr;
  }
  if (capture_client_ != nullptr) {
    static_cast<IAudioCaptureClient*>(capture_client_)->Release();
    capture_client_ = nullptr;
  }
  if (writer_) {
    writer_->Finish();
    writer_.reset();
  }
}

void WindowsRecorder::Pause() {
  if (running_ && !paused_) {
    paused_ = true;
    EmitState("paused");
  }
}

void WindowsRecorder::Resume() {
  if (running_ && paused_) {
    paused_ = false;
    EmitState("recording");
  }
}

std::optional<std::string> WindowsRecorder::Stop() {
  StopThread();
  if (!recorded_) {
    return std::nullopt;
  }
  recorded_ = false;
  std::string path = std::move(output_path_);
  output_path_.clear();
  EmitState("stopped");
  return path;
}

void WindowsRecorder::Cancel() {
  StopThread();
  if (recorded_ && !output_path_.empty()) {
    DeleteFileW(AudioEndpointCatalog::Utf8ToWide(output_path_).c_str());
  }
  recorded_ = false;
  output_path_.clear();
  EmitState("stopped");
}

bool WindowsRecorder::SetInputDevice(
    const std::optional<std::string>& device_id) {
  if (running_) {
    return false;
  }
  preferred_device_id_ = device_id;
  return true;
}

}  // namespace xue_hua_audio_windows
