import Flutter

/// A small wrapper around `FlutterEventChannel` that buffers events emitted
/// before the Dart side has subscribed, so no early state change is lost.
///
/// 对 `FlutterEventChannel` 的轻量封装：在 Dart 端尚未订阅前缓冲事件，
/// 避免早期状态变更丢失。
final class EventStream: NSObject, FlutterStreamHandler {
  private let channel: FlutterEventChannel
  private var sink: FlutterEventSink?
  private var pending: [[String: Any?]] = []

  init(messenger: FlutterBinaryMessenger, name: String) {
    channel = FlutterEventChannel(name: name, binaryMessenger: messenger)
    super.init()
    channel.setStreamHandler(self)
  }

  /// Sends [event] to Dart, buffering it when nobody listens yet.
  /// Must be called on the main thread.
  func send(_ event: [String: Any?]) {
    if let sink {
      sink(event)
    } else if pending.count < 128 {
      pending.append(event)
    }
  }

  /// Tears the channel down and clears pending buffered events.
  func dispose() {
    sink?(FlutterEndOfEventStream)
    sink = nil
    pending.removeAll()
    channel.setStreamHandler(nil)
  }

  func onListen(withArguments arguments: Any?, eventSink events: @escaping FlutterEventSink)
    -> FlutterError?
  {
    sink = events
    for event in pending {
      events(event)
    }
    pending.removeAll()
    return nil
  }

  func onCancel(withArguments arguments: Any?) -> FlutterError? {
    sink = nil
    return nil
  }
}
