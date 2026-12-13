import AVFoundation

/// Configures the shared `AVAudioSession` for playback or recording on iOS.
/// 为播放或录音配置共享的 `AVAudioSession`（纯 iOS）。
enum AudioSessionManager {
  /// Ensures a playback-capable session. Recording sessions are left
  /// untouched so playback can mix with an active recording.
  /// 确保会话可用于播放；已处于录音会话时保持不变，以便边录边播。
  static func activatePlayback() {
    let session = AVAudioSession.sharedInstance()
    if session.category != .playback && session.category != .playAndRecord {
      try? session.setCategory(.playback, mode: .default)
    }
    try? session.setActive(true)
  }

  /// Ensures the session category supports audio input so `availableInputs`
  /// is populated before `start()` is called.
  /// 确保音频会话类别支持输入，以便在 `start()` 前读取 `availableInputs`。
  static func ensureInputCategory() {
    let session = AVAudioSession.sharedInstance()
    if session.category != .playAndRecord && session.category != .record {
      try? session.setCategory(
        .playAndRecord,
        mode: .default,
        options: [.defaultToSpeaker, .allowBluetoothHFP, .mixWithOthers])
    }
  }

  /// Switches to a play-and-record session, optionally selecting the
  /// preferred input by its UID.
  /// 切换到可同时播放与录音的会话，并可按 UID 选择首选输入设备。
  static func activateRecording(preferredInputUid: String?) throws {
    let session = AVAudioSession.sharedInstance()
    if session.category == .playback {
      try? session.setActive(false, options: .notifyOthersOnDeactivation)
    }
    try session.setCategory(
      .playAndRecord,
      mode: .default,
      options: [.defaultToSpeaker, .allowBluetoothHFP, .mixWithOthers])
    if let uid = preferredInputUid,
      let input = session.availableInputs?.first(where: { $0.uid == uid })
    {
      try? session.setPreferredInput(input)
    }
    try session.setActive(true)
  }
}
