// IMFMediaEngineNotify implementation forwarding events to the platform thread.
// 将 IMFMediaEngine 通知转发到平台线程的回调类。
#ifndef XUE_HUA_AUDIO_WINDOWS_PLAYER_MEDIA_ENGINE_NOTIFY_H_
#define XUE_HUA_AUDIO_WINDOWS_PLAYER_MEDIA_ENGINE_NOTIFY_H_

#include <mfmediaengine.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <atomic>
#include <cstdint>
#include <memory>

#include "bridge/main_thread_dispatcher.h"

namespace xue_hua_audio_windows {

class WindowsPlayer;

class MediaEngineNotify
    : public Microsoft::WRL::RuntimeClass<
          Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
          IMFMediaEngineNotify> {
 public:
  void Init(WindowsPlayer* owner,
            std::shared_ptr<MainThreadDispatcher> dispatcher);
  void Detach();
  void SetGeneration(uint64_t generation);

  IFACEMETHODIMP EventNotify(DWORD event, DWORD_PTR param1,
                             DWORD param2) override;

 private:
  WindowsPlayer* owner_ = nullptr;
  std::shared_ptr<MainThreadDispatcher> dispatcher_;
  std::atomic<uint64_t> generation_{0};
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_PLAYER_MEDIA_ENGINE_NOTIFY_H_
