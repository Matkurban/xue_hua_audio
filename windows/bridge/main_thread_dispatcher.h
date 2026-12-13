// Marshals callbacks from worker threads onto the platform (UI) thread.
// 将工作线程上的回调调度回平台（UI）线程执行。
#ifndef XUE_HUA_AUDIO_WINDOWS_BRIDGE_MAIN_THREAD_DISPATCHER_H_
#define XUE_HUA_AUDIO_WINDOWS_BRIDGE_MAIN_THREAD_DISPATCHER_H_

#include <windows.h>

#include <functional>
#include <mutex>

namespace xue_hua_audio_windows {

class MainThreadDispatcher {
 public:
  MainThreadDispatcher();
  ~MainThreadDispatcher();

  MainThreadDispatcher(const MainThreadDispatcher&) = delete;
  MainThreadDispatcher& operator=(const MainThreadDispatcher&) = delete;

  void Post(std::function<void()> task) const;

 private:
  static constexpr UINT kRunTaskMessage = WM_APP + 0x5841;
  static constexpr const wchar_t* kClassName = L"XueHuaAudioDispatcherWindow";

  static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wparam,
                                  LPARAM lparam);

  mutable std::mutex mutex_;
  bool closed_ = false;
  HWND hwnd_ = nullptr;
};

}  // namespace xue_hua_audio_windows

#endif  // XUE_HUA_AUDIO_WINDOWS_BRIDGE_MAIN_THREAD_DISPATCHER_H_
