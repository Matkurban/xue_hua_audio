import CoreAudio

/// One hardware audio device returned by CoreAudio HAL on macOS.
/// macOS 上由 CoreAudio HAL 返回的单个硬件音频设备。
struct CoreAudioDevice {
  /// HAL object id (session-scoped). / HAL 对象 id（仅本次会话有效）。
  let id: AudioDeviceID
  /// Persistent unique identifier. / 持久的唯一标识。
  let uid: String
  /// Human-readable name. / 供人阅读的名称。
  let name: String
}
