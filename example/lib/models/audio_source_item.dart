import 'package:xue_hua_audio/xue_hua_audio.dart';

/// Descriptor for an audio source item shown in the player list.
/// 播放器列表中展示的音频来源描述。
class AudioSourceItem {
  /// Creates an audio source item. / 创建音频来源项。
  const AudioSourceItem({
    required this.id,
    required this.title,
    required this.subtitle,
    required this.source,
    this.isLocalFile = false,
  });

  /// Stable identifier for selection and widget keys. / 稳定标识。
  final String id;

  /// Display title. / 标题。
  final String title;

  /// Secondary description (path, asset key, or URL). / 副标题说明。
  final String subtitle;

  /// Underlying [AudioSource] passed to [AudioPlayer]. / 底层音频来源。
  final AudioSource source;

  /// Whether this item was picked from local storage. / 是否为本地选择文件。
  final bool isLocalFile;

  /// Built-in bundled asset audio files. / 内置 Asset 音频列表。
  static const List<AudioSourceItem> builtInAssets = [
    AudioSourceItem(
      id: 'asset-assets/audio/message_ring.wav',
      title: '消息提示音',
      subtitle: 'assets/audio/message_ring.wav',
      source: AudioSource.asset('assets/audio/message_ring.wav'),
    ),
    AudioSourceItem(
      id: 'asset-assets/audio/live_ring.wav',
      title: '来电铃声',
      subtitle: 'assets/audio/live_ring.wav',
      source: AudioSource.asset('assets/audio/live_ring.wav'),
    ),
    AudioSourceItem(
      id: 'asset-assets/audio/meeting_mic_turn_on.wav',
      title: '麦克风开启提示',
      subtitle: 'assets/audio/meeting_mic_turn_on.wav',
      source: AudioSource.asset('assets/audio/meeting_mic_turn_on.wav'),
    ),
    AudioSourceItem(
      id: 'asset-assets/audio/meeting_mic_turn_off.wav',
      title: '麦克风关闭提示',
      subtitle: 'assets/audio/meeting_mic_turn_off.wav',
      source: AudioSource.asset('assets/audio/meeting_mic_turn_off.wav'),
    ),
  ];
}
