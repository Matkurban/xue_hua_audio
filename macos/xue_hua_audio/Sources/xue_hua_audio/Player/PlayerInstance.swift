import AVFoundation
import FlutterMacOS

/// One macOS playback instance backed by `AVPlayer`.
/// 基于 `AVPlayer` 的单个 macOS 播放实例。
final class PlayerInstance: NSObject {
  private let events: EventStream
  private let player = AVPlayer()

  private var pendingLoad: ((Result<Int64?, Error>) -> Void)?
  private var statusObservation: NSKeyValueObservation?
  private var timeControlObservation: NSKeyValueObservation?
  private var endObserver: NSObjectProtocol?

  private var looping = false
  private var speed: Double = 1.0
  private var startedOnce = false
  private var stoppedByUser = false
  private var lastState: String?

  /// UID of the output device this player is routed to, `nil` = default.
  private(set) var outputDeviceUid: String?

  init(messenger: FlutterBinaryMessenger, id: Int64) {
    events = EventStream(messenger: messenger, name: "xue_hua_audio/player_events_\(id)")
    super.init()

    timeControlObservation = player.observe(\.timeControlStatus, options: [.new]) {
      [weak self] _, _ in
      DispatchQueue.main.async { self?.onTimeControlChanged() }
    }
  }

  private func onTimeControlChanged() {
    switch player.timeControlStatus {
    case .playing:
      startedOnce = true
      emitState("playing")
    case .waitingToPlayAtSpecifiedRate:
      emitState("loading")
    case .paused:
      guard pendingLoad == nil, player.currentItem != nil else { return }
      if stoppedByUser {
        emitState("stopped")
      } else if startedOnce {
        if lastState != "completed" {
          emitState("paused")
        }
      }
    @unknown default:
      break
    }
  }

  private func emitState(_ state: String) {
    guard state != lastState else { return }
    lastState = state
    events.send(["type": "state", "state": state])
  }

  private static func durationMs(of item: AVPlayerItem) -> Int64? {
    let duration = item.duration
    guard duration.isNumeric else { return nil }
    return Int64(duration.seconds * 1000.0)
  }

  func setSource(
    url: URL, headers: [String: String]?, callback: @escaping (Result<Int64?, Error>) -> Void
  ) {
    pendingLoad?(
      .failure(
        PigeonError(
          code: "sourceLoadFailed", message: "Replaced by a newer setSource call", details: nil)))
    pendingLoad = callback
    startedOnce = false
    stoppedByUser = false
    lastState = nil
    emitState("loading")

    var options: [String: Any] = [:]
    if let headers, !headers.isEmpty {
      options["AVURLAssetHTTPHeaderFieldsKey"] = headers
    }
    let asset = AVURLAsset(url: url, options: options)
    let item = AVPlayerItem(asset: asset)

    statusObservation?.invalidate()
    statusObservation = item.observe(\.status, options: [.new]) { [weak self] observedItem, _ in
      DispatchQueue.main.async { self?.onItemStatusChanged(observedItem) }
    }
    if let endObserver {
      NotificationCenter.default.removeObserver(endObserver)
    }
    endObserver = NotificationCenter.default.addObserver(
      forName: .AVPlayerItemDidPlayToEndTime, object: item, queue: .main
    ) { [weak self] notification in
      guard let self,
        let endedItem = notification.object as? AVPlayerItem,
        endedItem === self.player.currentItem
      else { return }
      self.onPlayedToEnd()
    }
    player.replaceCurrentItem(with: item)
  }

  private func onItemStatusChanged(_ item: AVPlayerItem) {
    guard item === player.currentItem else { return }
    switch item.status {
    case .readyToPlay:
      guard let load = pendingLoad else { return }
      pendingLoad = nil
      let ms = Self.durationMs(of: item)
      events.send(["type": "duration", "durationMs": ms])
      emitState("ready")
      load(.success(ms))
    case .failed:
      let message = item.error?.localizedDescription ?? "Failed to load source"
      if let load = pendingLoad {
        pendingLoad = nil
        load(.failure(PigeonError(code: "sourceLoadFailed", message: message, details: nil)))
      } else {
        events.send([
          "type": "error", "code": "playbackFailed", "message": message, "details": nil,
        ])
        emitState("error")
      }
    default:
      break
    }
  }

  private func onPlayedToEnd() {
    if looping {
      player.seek(to: .zero)
      player.rate = Float(speed)
      return
    }
    emitState("completed")
  }

  func play() {
    stoppedByUser = false
    if lastState == "completed" {
      lastState = nil
      player.seek(to: .zero)
    }
    player.rate = Float(speed)
  }

  func pause() {
    player.pause()
  }

  func stop() {
    stoppedByUser = true
    player.pause()
    player.seek(to: .zero)
    emitState("stopped")
  }

  func seekTo(positionMs: Int64, callback: @escaping (Result<Void, Error>) -> Void) {
    let clampedMs = max(0, positionMs)
    let time = CMTime(value: clampedMs, timescale: 1000)
    player.seek(to: time, toleranceBefore: .zero, toleranceAfter: .zero) { _ in
      DispatchQueue.main.async {
        callback(.success(()))
      }
    }
    if lastState == "completed" {
      lastState = nil
      emitState("ready")
    }
  }

  func setVolume(_ volume: Double) {
    player.volume = Float(min(max(volume, 0), 1))
  }

  func setSpeed(_ speed: Double) throws {
    guard speed.isFinite, speed > 0 else {
      throw PigeonError(
        code: "invalidArgument", message: "speed must be finite and > 0", details: nil)
    }
    self.speed = speed
    if player.timeControlStatus == .playing {
      player.rate = Float(speed)
    }
  }

  func setLooping(_ looping: Bool) {
    self.looping = looping
  }

  func setOutputDevice(uid: String?) throws {
    if let uid {
      guard CoreAudioDevices.device(forUid: uid, input: false) != nil else {
        throw PigeonError(
          code: "deviceNotFound", message: "No output device with uid \(uid)", details: nil)
      }
    }
    player.audioOutputDeviceUniqueID = uid
    outputDeviceUid = uid
  }

  func position() -> Int64 {
    let time = player.currentTime()
    guard time.isNumeric else { return 0 }
    return Int64(time.seconds * 1000.0)
  }

  func duration() -> Int64? {
    guard let item = player.currentItem else { return nil }
    return Self.durationMs(of: item)
  }

  func dispose() {
    if let load = pendingLoad {
      pendingLoad = nil
      load(
        .failure(
          PigeonError(code: "instanceNotFound", message: "Player disposed", details: nil)))
    }
    statusObservation?.invalidate()
    timeControlObservation?.invalidate()
    if let endObserver {
      NotificationCenter.default.removeObserver(endObserver)
    }
    player.replaceCurrentItem(with: nil)
    events.dispose()
  }
}
