#include "bridge/main_thread_dispatcher.h"

namespace xue_hua_audio_windows {

MainThreadDispatcher::MainThreadDispatcher() {
  WNDCLASSW window_class = {};
  window_class.lpfnWndProc = WndProc;
  window_class.hInstance = GetModuleHandleW(nullptr);
  window_class.lpszClassName = kClassName;
  RegisterClassW(&window_class);
  hwnd_ = CreateWindowExW(0, kClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                          nullptr, window_class.hInstance, nullptr);
}

MainThreadDispatcher::~MainThreadDispatcher() {
  HWND hwnd_to_destroy = nullptr;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    closed_ = true;
    hwnd_to_destroy = hwnd_;
    hwnd_ = nullptr;
  }
  if (hwnd_to_destroy != nullptr) {
    MSG msg = {};
    while (PeekMessageW(&msg, hwnd_to_destroy, kRunTaskMessage, kRunTaskMessage,
                        PM_REMOVE)) {
      auto* task = reinterpret_cast<std::function<void()>*>(msg.lParam);
      delete task;
    }
    DestroyWindow(hwnd_to_destroy);
  }
}

void MainThreadDispatcher::Post(std::function<void()> task) const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (closed_ || hwnd_ == nullptr) {
    return;
  }
  auto* heap_task = new std::function<void()>(std::move(task));
  if (!PostMessageW(hwnd_, kRunTaskMessage, 0,
                    reinterpret_cast<LPARAM>(heap_task))) {
    delete heap_task;
  }
}

LRESULT CALLBACK MainThreadDispatcher::WndProc(HWND hwnd, UINT message,
                                               WPARAM wparam, LPARAM lparam) {
  if (message == kRunTaskMessage) {
    auto* task = reinterpret_cast<std::function<void()>*>(lparam);
    (*task)();
    delete task;
    return 0;
  }
  return DefWindowProcW(hwnd, message, wparam, lparam);
}

}  // namespace xue_hua_audio_windows
