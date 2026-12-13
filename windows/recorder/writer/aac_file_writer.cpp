#include "recorder/writer/aac_file_writer.h"

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <windows.h>

#include <cstring>

#include "bridge/audio_endpoint_catalog.h"

using Microsoft::WRL::ComPtr;

namespace xue_hua_audio_windows {

AacFileWriter::AacFileWriter(const std::string& path, int sample_rate,
                             int channels, int bit_rate) {
  const std::wstring wide_path = AudioEndpointCatalog::Utf8ToWide(path);
  HRESULT hr = MFCreateSinkWriterFromURL(wide_path.c_str(), nullptr, nullptr,
                                         &writer_);
  if (FAILED(hr) || !writer_) {
    writer_.Reset();
    return;
  }

  ComPtr<IMFMediaType> out_type;
  if (FAILED(MFCreateMediaType(&out_type)) || !out_type) {
    writer_.Reset();
    DeleteFileW(wide_path.c_str());
    return;
  }
  out_type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
  out_type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
  out_type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
  out_type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, sample_rate);
  out_type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
  out_type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bit_rate / 8);
  hr = writer_->AddStream(out_type.Get(), &stream_index_);
  if (FAILED(hr)) {
    writer_.Reset();
    DeleteFileW(wide_path.c_str());
    return;
  }

  ComPtr<IMFMediaType> in_type;
  if (FAILED(MFCreateMediaType(&in_type)) || !in_type) {
    writer_.Reset();
    DeleteFileW(wide_path.c_str());
    return;
  }
  in_type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
  in_type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
  in_type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
  in_type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, sample_rate);
  in_type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
  in_type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, channels * 2);
  in_type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,
                     sample_rate * channels * 2);
  hr = writer_->SetInputMediaType(stream_index_, in_type.Get(), nullptr);
  if (FAILED(hr) || FAILED(writer_->BeginWriting())) {
    writer_.Reset();
    DeleteFileW(wide_path.c_str());
    return;
  }
  bytes_per_second_ = static_cast<LONGLONG>(sample_rate) * channels * 2;
}

bool AacFileWriter::Write(const BYTE* data, size_t count) {
  if (!writer_) {
    return false;
  }
  if (count == 0) {
    return true;
  }
  ComPtr<IMFMediaBuffer> buffer;
  if (FAILED(MFCreateMemoryBuffer(static_cast<DWORD>(count), &buffer)) ||
      !buffer) {
    return false;
  }
  BYTE* dest = nullptr;
  if (FAILED(buffer->Lock(&dest, nullptr, nullptr)) || dest == nullptr) {
    return false;
  }
  std::memcpy(dest, data, count);
  buffer->Unlock();
  if (FAILED(buffer->SetCurrentLength(static_cast<DWORD>(count)))) {
    return false;
  }

  ComPtr<IMFSample> sample;
  if (FAILED(MFCreateSample(&sample)) || !sample) {
    return false;
  }
  if (FAILED(sample->AddBuffer(buffer.Get()))) {
    return false;
  }
  const LONGLONG duration =
      static_cast<LONGLONG>(count) * 10'000'000LL / bytes_per_second_;
  sample->SetSampleTime(presentation_time_);
  sample->SetSampleDuration(duration);
  presentation_time_ += duration;
  return SUCCEEDED(writer_->WriteSample(stream_index_, sample.Get()));
}

void AacFileWriter::Finish() {
  if (writer_) {
    writer_->Finalize();
    writer_.Reset();
  }
}

}  // namespace xue_hua_audio_windows
