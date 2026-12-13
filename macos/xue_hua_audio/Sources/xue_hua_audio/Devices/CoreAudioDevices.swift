import CoreAudio
import Foundation

/// CoreAudio HAL helpers to enumerate audio devices on macOS.
/// macOS 上基于 CoreAudio HAL 的音频设备枚举工具。
enum CoreAudioDevices {
  // Element 0 == kAudioObjectPropertyElementMain (macOS 12+) ==
  // kAudioObjectPropertyElementMaster (deprecated); use the raw value to
  // support the 10.15 deployment target without warnings.
  private static let elementMain: AudioObjectPropertyElement = 0

  /// Lists devices that have at least one stream in the wanted direction.
  static func devices(input: Bool) -> [CoreAudioDevice] {
    allDeviceIDs().compactMap { id in
      guard streamCount(id, input: input) > 0,
        let uid = stringProperty(id, selector: kAudioDevicePropertyDeviceUID)
      else { return nil }
      let name = stringProperty(id, selector: kAudioObjectPropertyName) ?? "Device \(id)"
      return CoreAudioDevice(id: id, uid: uid, name: name)
    }
  }

  /// Finds a device by its persistent UID.
  static func device(forUid uid: String, input: Bool) -> CoreAudioDevice? {
    devices(input: input).first { $0.uid == uid }
  }

  /// Finds a device by its HAL id.
  static func device(forId deviceId: AudioDeviceID, input: Bool) -> CoreAudioDevice? {
    devices(input: input).first { $0.id == deviceId }
  }

  private static func allDeviceIDs() -> [AudioDeviceID] {
    var address = AudioObjectPropertyAddress(
      mSelector: kAudioHardwarePropertyDevices,
      mScope: kAudioObjectPropertyScopeGlobal,
      mElement: elementMain)
    var size: UInt32 = 0
    let system = AudioObjectID(kAudioObjectSystemObject)
    guard AudioObjectGetPropertyDataSize(system, &address, 0, nil, &size) == noErr,
      size > 0
    else { return [] }
    var ids = [AudioDeviceID](
      repeating: 0, count: Int(size) / MemoryLayout<AudioDeviceID>.size)
    guard AudioObjectGetPropertyData(system, &address, 0, nil, &size, &ids) == noErr
    else { return [] }
    return ids
  }

  private static func streamCount(_ id: AudioDeviceID, input: Bool) -> Int {
    var address = AudioObjectPropertyAddress(
      mSelector: kAudioDevicePropertyStreams,
      mScope: input ? kAudioDevicePropertyScopeInput : kAudioDevicePropertyScopeOutput,
      mElement: elementMain)
    var size: UInt32 = 0
    guard AudioObjectGetPropertyDataSize(id, &address, 0, nil, &size) == noErr
    else { return 0 }
    return Int(size) / MemoryLayout<AudioStreamID>.size
  }

  private static func stringProperty(
    _ id: AudioDeviceID, selector: AudioObjectPropertySelector
  ) -> String? {
    var address = AudioObjectPropertyAddress(
      mSelector: selector,
      mScope: kAudioObjectPropertyScopeGlobal,
      mElement: elementMain)
    var size = UInt32(MemoryLayout<CFString?>.size)
    var value: CFString?
    let status = withUnsafeMutablePointer(to: &value) { pointer in
      AudioObjectGetPropertyData(id, &address, 0, nil, &size, pointer)
    }
    guard status == noErr, let value else { return nil }
    return value as String
  }
}
