#include "player/media_engine_notify.h"

#include "player/windows_player.h"

namespace xue_hua_audio_windows {

void MediaEngineNotify::Init(WindowsPlayer* owner,
                             std::shared_ptr<MainThreadDispatcher> dispatcher) {
  owner_ = owner;
  dispatcher_ = std::move(dispatcher);
}

void MediaEngineNotify::Detach() { owner_ = nullptr; }

void MediaEngineNotify::SetGeneration(uint64_t generation) {
  generation_.store(generation, std::memory_order_release);
}

IFACEMETHODIMP MediaEngineNotify::EventNotify(DWORD event, DWORD_PTR param1,
                                              DWORD param2) {
  Microsoft::WRL::ComPtr<MediaEngineNotify> self(this);
  const uint64_t generation = generation_.load(std::memory_order_acquire);
  dispatcher_->Post([self, generation, event, param1, param2]() {
    if (self->owner_ != nullptr) {
      self->owner_->OnEngineEvent(generation, event, param1, param2);
    }
  });
  return S_OK;
}

}  // namespace xue_hua_audio_windows
