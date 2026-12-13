import AVFoundation
import Flutter

/// Entry point of the iOS implementation: registers the Pigeon host
/// APIs and manages players, recorders, permissions and asset resolution.
///
/// iOS 实现入口：注册 Pigeon Host API，并管理播放器、录音机、权限与 Asset 资源解析。
public class XueHuaAudioIosPlugin: NSObject, FlutterPlugin, AudioPlayerHostApi,
  AudioRecorderHostApi, @unchecked Sendable
{
  public static func register(with registrar: FlutterPluginRegistrar) {
    let messenger = registrar.messenger()
    let plugin = XueHuaAudioIosPlugin(messenger: messenger, registrar: registrar)
    registrar.publish(plugin)
    AudioPlayerHostApiSetup.setUp(binaryMessenger: messenger, api: plugin)
    AudioRecorderHostApiSetup.setUp(binaryMessenger: messenger, api: plugin)
  }

  public func detachFromEngine(for registrar: FlutterPluginRegistrar) {
    AudioPlayerHostApiSetup.setUp(binaryMessenger: messenger, api: nil)
    AudioRecorderHostApiSetup.setUp(binaryMessenger: messenger, api: nil)
    disposeAllInstances()
  }

  deinit {
    disposeAllInstances()
  }

  private let messenger: FlutterBinaryMessenger
  private let registrar: FlutterPluginRegistrar

  private var players: [Int64: PlayerInstance] = [:]
  private var recorders: [Int64: RecorderInstance] = [:]
  private var nextPlayerId: Int64 = 1
  private var nextRecorderId: Int64 = 1

  init(messenger: FlutterBinaryMessenger, registrar: FlutterPluginRegistrar) {
    self.messenger = messenger
    self.registrar = registrar
  }

  private func disposeAllInstances() {
    players.values.forEach { $0.dispose() }
    players.removeAll()
    recorders.values.forEach { $0.dispose() }
    recorders.removeAll()
  }

  private func resolveUrl(_ source: AudioSourceMessage) throws -> URL {
    switch source.type {
    case .file:
      return URL(fileURLWithPath: source.uri)
    case .url:
      guard let url = URL(string: source.uri) else {
        throw PigeonError(
          code: "sourceLoadFailed", message: "Invalid URL: \(source.uri)", details: nil)
      }
      return url
    case .asset:
      let key = registrar.lookupKey(forAsset: source.uri)
      let path = (Bundle.main.bundlePath as NSString).appendingPathComponent(key)
      guard FileManager.default.fileExists(atPath: path) else {
        throw PigeonError(
          code: "sourceLoadFailed", message: "Asset not found: \(source.uri)", details: nil)
      }
      return URL(fileURLWithPath: path)
    }
  }

  private func performOnMain<T>(_ body: @escaping () throws -> T) async throws -> T {
    try await withCheckedThrowingContinuation { continuation in
      DispatchQueue.main.async {
        continuation.resume(with: Result { try body() })
      }
    }
  }

  // MARK: - AudioPlayerHostApi

  private func playerOf(_ id: Int64) throws -> PlayerInstance {
    guard let player = players[id] else {
      throw PigeonError(code: "instanceNotFound", message: "No player with id \(id)", details: nil)
    }
    return player
  }

  func createPlayer() throws -> Int64 {
    let id = nextPlayerId
    nextPlayerId += 1
    players[id] = PlayerInstance(messenger: messenger, id: id)
    return id
  }

  func setSource(playerId: Int64, source: AudioSourceMessage) async throws -> Int64? {
    try await withCheckedThrowingContinuation { continuation in
      DispatchQueue.main.async {
        do {
          let player = try self.playerOf(playerId)
          let url = try self.resolveUrl(source)
          player.setSource(url: url, headers: source.headers) { result in
            continuation.resume(with: result)
          }
        } catch {
          continuation.resume(throwing: error)
        }
      }
    }
  }

  func play(playerId: Int64) throws {
    try playerOf(playerId).play()
  }

  func pause(playerId: Int64) throws {
    try playerOf(playerId).pause()
  }

  func stop(playerId: Int64) throws {
    try playerOf(playerId).stop()
  }

  func seekTo(playerId: Int64, positionMs: Int64) async throws {
    try await withCheckedThrowingContinuation { continuation in
      DispatchQueue.main.async {
        do {
          try self.playerOf(playerId).seekTo(positionMs: positionMs) { result in
            continuation.resume(with: result)
          }
        } catch {
          continuation.resume(throwing: error)
        }
      }
    }
  }

  func setVolume(playerId: Int64, volume: Double) throws {
    try playerOf(playerId).setVolume(volume)
  }

  func setSpeed(playerId: Int64, speed: Double) throws {
    try playerOf(playerId).setSpeed(speed)
  }

  func setLooping(playerId: Int64, looping: Bool) throws {
    try playerOf(playerId).setLooping(looping)
  }

  func getPosition(playerId: Int64) throws -> Int64 {
    try playerOf(playerId).position()
  }

  func getDuration(playerId: Int64) throws -> Int64? {
    try playerOf(playerId).duration()
  }

  func listOutputDevices() async throws -> [AudioDeviceMessage] {
    try await performOnMain {
      let outputs = AVAudioSession.sharedInstance().currentRoute.outputs
      return outputs.map { AudioDeviceMessage(id: $0.uid, label: $0.portName) }
    }
  }

  func getOutputDevice(playerId: Int64) async throws -> AudioDeviceMessage? {
    try await performOnMain {
      _ = try self.playerOf(playerId)
      let output = AVAudioSession.sharedInstance().currentRoute.outputs.first
      return output.map { AudioDeviceMessage(id: $0.uid, label: $0.portName) }
    }
  }

  func setOutputDevice(playerId: Int64, deviceId: String?) async throws {
    try await performOnMain {
      _ = try self.playerOf(playerId)
      _ = deviceId
      throw PigeonError(
        code: "unsupported",
        message: "iOS does not allow apps to route playback to a specific output device",
        details: nil)
    }
  }

  func disposePlayer(playerId: Int64) throws {
    players.removeValue(forKey: playerId)?.dispose()
  }

  // MARK: - AudioRecorderHostApi

  private func recorderOf(_ id: Int64) throws -> RecorderInstance {
    guard let recorder = recorders[id] else {
      throw PigeonError(
        code: "instanceNotFound", message: "No recorder with id \(id)", details: nil)
    }
    return recorder
  }

  func createRecorder() throws -> Int64 {
    let id = nextRecorderId
    nextRecorderId += 1
    recorders[id] = RecorderInstance(messenger: messenger, id: id)
    return id
  }

  func hasPermission() async throws -> Bool {
    let status = try await performOnMain {
      AVCaptureDevice.authorizationStatus(for: .audio)
    }
    switch status {
    case .authorized:
      return true
    case .notDetermined:
      return try await withCheckedThrowingContinuation { continuation in
        AVCaptureDevice.requestAccess(for: .audio) { granted in
          DispatchQueue.main.async {
            continuation.resume(returning: granted)
          }
        }
      }
    default:
      return false
    }
  }

  func listInputDevices() async throws -> [AudioDeviceMessage] {
    try await performOnMain {
      AudioSessionManager.ensureInputCategory()
      let inputs = AVAudioSession.sharedInstance().availableInputs ?? []
      return inputs.map { AudioDeviceMessage(id: $0.uid, label: $0.portName) }
    }
  }

  func getInputDevice(recorderId: Int64) async throws -> AudioDeviceMessage? {
    try await performOnMain {
      guard let deviceId = try self.recorderOf(recorderId).currentInputDeviceId() else {
        return nil
      }
      AudioSessionManager.ensureInputCategory()
      let session = AVAudioSession.sharedInstance()
      let port =
        session.currentRoute.inputs.first(where: { $0.uid == deviceId })
        ?? session.availableInputs?.first(where: { $0.uid == deviceId })
      return AudioDeviceMessage(id: deviceId, label: port?.portName ?? deviceId)
    }
  }

  func setInputDevice(recorderId: Int64, deviceId: String?) async throws {
    try await performOnMain {
      try self.recorderOf(recorderId).setInputDevice(deviceId: deviceId)
    }
  }

  func start(recorderId: Int64, config: RecordConfigMessage, path: String) async throws {
    try await withCheckedThrowingContinuation { continuation in
      DispatchQueue.main.async {
        do {
          try self.recorderOf(recorderId).start(config: config, path: path) { result in
            continuation.resume(with: result)
          }
        } catch {
          continuation.resume(throwing: error)
        }
      }
    }
  }

  func pause(recorderId: Int64) throws {
    try recorderOf(recorderId).pause()
  }

  func resume(recorderId: Int64) throws {
    try recorderOf(recorderId).resume()
  }

  func stop(recorderId: Int64) async throws -> String? {
    try await withCheckedThrowingContinuation { continuation in
      DispatchQueue.main.async {
        do {
          try self.recorderOf(recorderId).stop { result in
            continuation.resume(with: result)
          }
        } catch {
          continuation.resume(throwing: error)
        }
      }
    }
  }

  func cancel(recorderId: Int64) async throws {
    try await withCheckedThrowingContinuation { continuation in
      DispatchQueue.main.async {
        do {
          try self.recorderOf(recorderId).cancel { result in
            continuation.resume(with: result)
          }
        } catch {
          continuation.resume(throwing: error)
        }
      }
    }
  }

  func disposeRecorder(recorderId: Int64) throws {
    recorders.removeValue(forKey: recorderId)?.dispose()
  }
}
