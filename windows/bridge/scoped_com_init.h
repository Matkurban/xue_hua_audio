// RAII COM initialization guard for worker threads.
// 工作线程专用的 RAII COM 初始化守卫。
#ifndef XUE_HUA_AUDIO_WINDOWS_BRIDGE_SCOPED_COM_INIT_H_
#define XUE_HUA_AUDIO_WINDOWS_BRIDGE_SCOPED_COM_INIT_H_

#include <objbase.h>

namespace xue_hua_audio_windows {

class ScopedComInit {
 public:
  explicit ScopedComInit(DWORD coinit = COINIT_MULTITHREADED)
      : hr_(CoInitializeEx(nullptr, coinit)) {}

  ~ScopedComInit() {
    if (SUCCEEDED(hr_)) {
      CoUninitialize();
    }
  }

  ScopedComInit(const ScopedComInit&) = delete;
  ScopedComInit& operator=(const ScopedComInit&) = delete;

  bool Succeeded() const { return SUCCEEDED(hr_) || hr_ == RPC_E_CHANGED_MODE; }

 private:
  HRESULT hr_;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_BRIDGE_SCOPED_COM_INIT_H_
