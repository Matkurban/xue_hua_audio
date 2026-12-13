import AVFoundation
import AudioToolbox
import FlutterMacOS

/// One macOS microphone recording instance backed by `AVAudioEngine`.
/// 基于 `AVAudioEngine` 的单个 macOS 麦克风录音实例。
final class RecorderInstance {
  private let events: EventStream
  private let ioQueue = DispatchQueue(label: "com.xuehua.xue_hua_audio.macos.recorder.io")

  private var engine: AVAudioEngine?
  private var file: AVAudioFile?
  private var converter: AVAudioConverter?
  private var fileFormat: AVAudioFormat?

  private var paused = false
  private var isWritingFailed = false
  private var outputPath: String?
  private var maxDb: Double = -160
  private var lastEmit = DispatchTime.now()
  private var amplitudeInterval: Double = 0.1
  private var intervalPeak: Float = 0
  private var preferredInputDeviceId: String?

  init(messenger: FlutterBinaryMessenger, id: Int64) {
    events = EventStream(messenger: messenger, name: "xue_hua_audio/recorder_events_\(id)")
  }

  private func emitState(_ state: String) {
    events.send(["type": "state", "state": state])
  }

  func start(
    config: RecordConfigMessage, path: String, callback: @escaping (Result<Void, Error>) -> Void
  ) {
    guard engine == nil else {
      callback(
        .failure(
          PigeonError(code: "invalidState", message: "Recorder is already recording", details: nil))
      )
      return
    }

    if config.encoder == .opus {
      callback(
        .failure(
          PigeonError(
            code: "unsupportedEncoder", message: "Opus is not supported on macOS", details: nil)))
      return
    }

    guard AVCaptureDevice.authorizationStatus(for: .audio) == .authorized else {
      callback(
        .failure(
          PigeonError(
            code: "permissionDenied", message: "Microphone permission not granted", details: nil)))
      return
    }

    guard !path.isEmpty else {
      callback(
        .failure(
          PigeonError(code: "recordingFailed", message: "Output path cannot be empty", details: nil)
        ))
      return
    }
    let url = URL(fileURLWithPath: path)
    let parentDir = url.deletingLastPathComponent()
    do {
      try FileManager.default.createDirectory(at: parentDir, withIntermediateDirectories: true)
    } catch {
      let code = Self.isPermissionError(error) ? "permissionDenied" : "recordingFailed"
      callback(
        .failure(
          PigeonError(
            code: code,
            message: "Cannot create output directory: \(error.localizedDescription)",
            details: nil)))
      return
    }

    let settings: [String: Any]
    switch config.encoder {
    case .wav:
      settings = [
        AVFormatIDKey: kAudioFormatLinearPCM,
        AVSampleRateKey: Double(config.sampleRate),
        AVNumberOfChannelsKey: Int(config.numChannels),
        AVLinearPCMBitDepthKey: 16,
        AVLinearPCMIsFloatKey: false,
        AVLinearPCMIsBigEndianKey: false,
        AVLinearPCMIsNonInterleaved: false,
      ]
    case .aacLc:
      settings = [
        AVFormatIDKey: kAudioFormatMPEG4AAC,
        AVSampleRateKey: Double(config.sampleRate),
        AVNumberOfChannelsKey: Int(config.numChannels),
        AVEncoderBitRateKey: Int(config.bitRate),
      ]
    case .opus:
      callback(
        .failure(
          PigeonError(
            code: "unsupportedEncoder", message: "Opus is not supported on macOS", details: nil)))
      return
    }

    let wantedDeviceId = config.deviceId ?? preferredInputDeviceId
    let engine = AVAudioEngine()
    let input = engine.inputNode

    if let wantedDeviceId {
      do {
        try Self.bindInputDevice(of: engine, toUid: wantedDeviceId)
      } catch {
        callback(.failure(error))
        return
      }
    }

    let inputFormat = input.outputFormat(forBus: 0)
    guard inputFormat.sampleRate > 0 else {
      callback(
        .failure(
          PigeonError(code: "recordingFailed", message: "No audio input available", details: nil)))
      return
    }

    let file: AVAudioFile
    do {
      file = try AVAudioFile(forWriting: url, settings: settings)
    } catch {
      let code = Self.isPermissionError(error) ? "permissionDenied" : "recordingFailed"
      callback(
        .failure(
          PigeonError(
            code: code, message: "Cannot open output: \(error.localizedDescription)",
            details: nil)))
      return
    }

    let processingFormat = file.processingFormat
    let converter: AVAudioConverter?
    if inputFormat == processingFormat {
      converter = nil
    } else {
      guard let createdConverter = AVAudioConverter(from: inputFormat, to: processingFormat) else {
        try? FileManager.default.removeItem(atPath: path)
        callback(
          .failure(
            PigeonError(
              code: "recordingFailed",
              message: "Cannot convert audio format from \(inputFormat) to \(processingFormat)",
              details: nil)))
        return
      }
      converter = createdConverter
    }

    self.engine = engine
    self.outputPath = path
    ioQueue.sync {
      self.file = file
      self.converter = converter
      self.fileFormat = processingFormat
      self.paused = false
      self.isWritingFailed = false
      self.maxDb = -160
      self.amplitudeInterval = Double(config.amplitudeIntervalMs) / 1000.0
      self.lastEmit = DispatchTime.now()
      self.intervalPeak = 0
    }

    input.installTap(onBus: 0, bufferSize: 2048, format: inputFormat) {
      [weak self] buffer, _ in
      self?.handleBuffer(buffer)
    }

    do {
      engine.prepare()
      try engine.start()
    } catch {
      input.removeTap(onBus: 0)
      cleanup()
      outputPath = nil
      try? FileManager.default.removeItem(atPath: path)
      callback(
        .failure(
          PigeonError(
            code: "recordingFailed",
            message: "Cannot start audio engine: \(error.localizedDescription)", details: nil)))
      return
    }

    emitState("recording")
    callback(.success(()))
  }

  private func handleBuffer(_ buffer: AVAudioPCMBuffer) {
    ioQueue.sync {
      guard !paused, !isWritingFailed, let file else { return }

      var peak: Float = 0
      if let channels = buffer.floatChannelData {
        let frameCount = Int(buffer.frameLength)
        for channel in 0..<Int(buffer.format.channelCount) {
          let samples = channels[channel]
          for i in 0..<frameCount {
            peak = max(peak, abs(samples[i]))
          }
        }
      }
      intervalPeak = max(intervalPeak, peak)

      let now = DispatchTime.now()
      let elapsed = Double(now.uptimeNanoseconds - lastEmit.uptimeNanoseconds) / 1_000_000_000
      if elapsed >= amplitudeInterval {
        lastEmit = now
        let db = intervalPeak > 0 ? Double(20 * log10(intervalPeak)) : -160.0
        intervalPeak = 0
        maxDb = max(maxDb, db)
        let currentMax = maxDb
        DispatchQueue.main.async { [weak self] in
          self?.events.send(["type": "amplitude", "current": db, "max": currentMax])
        }
      }

      do {
        if let converter, let fileFormat {
          let ratio = fileFormat.sampleRate / buffer.format.sampleRate
          let capacity = AVAudioFrameCount(Double(buffer.frameLength) * ratio) + 32
          guard
            let converted = AVAudioPCMBuffer(pcmFormat: fileFormat, frameCapacity: capacity)
          else { return }
          var consumed = false
          var conversionError: NSError?
          converter.convert(to: converted, error: &conversionError) { _, status in
            if consumed {
              status.pointee = .noDataNow
              return nil
            }
            consumed = true
            status.pointee = .haveData
            return buffer
          }
          if let conversionError {
            throw conversionError
          }
          if converted.frameLength > 0 {
            try file.write(from: converted)
          }
        } else {
          try file.write(from: buffer)
        }
      } catch {
        isWritingFailed = true
        let message = "Write failed: \(error.localizedDescription)"
        DispatchQueue.main.async { [weak self] in
          self?.events.send([
            "type": "error", "code": "recordingFailed", "message": message, "details": nil,
          ])
          self?.emitState("error")
          self?.stopEngine()
        }
      }
    }
  }

  private static func isPermissionError(_ error: Error) -> Bool {
    let nsError = error as NSError
    switch nsError.domain {
    case NSCocoaErrorDomain:
      if nsError.code == NSFileWriteNoPermissionError
        || nsError.code == NSFileReadNoPermissionError
      {
        return true
      }
    case NSPOSIXErrorDomain:
      if nsError.code == Int(EACCES) || nsError.code == Int(EPERM) || nsError.code == Int(EROFS) {
        return true
      }
    case NSOSStatusErrorDomain, "com.apple.coreaudio.avfaudio":
      if nsError.code == -54 || nsError.code == Int(kAudioFilePermissionsError) {
        return true
      }
    default:
      break
    }
    if let underlying = nsError.userInfo[NSUnderlyingErrorKey] as? Error {
      return isPermissionError(underlying)
    }
    return false
  }

  private static func bindInputDevice(of engine: AVAudioEngine, toUid uid: String) throws {
    guard let device = CoreAudioDevices.device(forUid: uid, input: true) else {
      throw PigeonError(
        code: "deviceNotFound", message: "No input device with uid \(uid)", details: nil)
    }
    guard let unit = engine.inputNode.audioUnit else {
      throw PigeonError(
        code: "recordingFailed", message: "Input audio unit unavailable", details: nil)
    }
    var deviceId = device.id
    let status = AudioUnitSetProperty(
      unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0,
      &deviceId, UInt32(MemoryLayout<AudioDeviceID>.size))
    guard status == noErr else {
      throw PigeonError(
        code: "recordingFailed", message: "Cannot select input device (OSStatus \(status))",
        details: nil)
    }
  }

  func setInputDevice(deviceId: String?) throws {
    guard engine == nil else {
      throw PigeonError(
        code: "invalidState",
        message: "Cannot switch the input device while recording on macOS", details: nil)
    }
    if let deviceId, CoreAudioDevices.device(forUid: deviceId, input: true) == nil {
      throw PigeonError(
        code: "deviceNotFound", message: "No input device with uid \(deviceId)", details: nil)
    }
    preferredInputDeviceId = deviceId
  }

  func currentInputDeviceId() -> String? {
    preferredInputDeviceId
  }

  func pause() {
    guard engine != nil else { return }
    let didPause = ioQueue.sync { () -> Bool in
      guard !paused else { return false }
      paused = true
      return true
    }
    if didPause {
      emitState("paused")
    }
  }

  func resume() {
    guard engine != nil else { return }
    let didResume = ioQueue.sync { () -> Bool in
      guard paused else { return false }
      paused = false
      return true
    }
    if didResume {
      emitState("recording")
    }
  }

  func stop(callback: @escaping (Result<String?, Error>) -> Void) {
    let path = outputPath
    outputPath = nil
    stopEngine()
    if path != nil { emitState("stopped") }
    callback(.success(path))
  }

  func cancel(callback: @escaping (Result<Void, Error>) -> Void) {
    let path = outputPath
    outputPath = nil
    stopEngine()
    if let path {
      try? FileManager.default.removeItem(atPath: path)
    }
    emitState("stopped")
    callback(.success(()))
  }

  func dispose() {
    let activePath = engine != nil ? outputPath : nil
    outputPath = nil
    stopEngine()
    if let activePath {
      try? FileManager.default.removeItem(atPath: activePath)
    }
    events.dispose()
  }

  private func stopEngine() {
    if let engine {
      engine.inputNode.removeTap(onBus: 0)
      engine.stop()
    }
    cleanup()
  }

  private func cleanup() {
    engine = nil
    ioQueue.sync {
      file = nil
      converter = nil
      fileFormat = nil
      paused = false
    }
  }
}
