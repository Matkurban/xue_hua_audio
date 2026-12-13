import 'package:flutter/foundation.dart';
import 'package:signal_wire/signal_wire.dart';
import 'package:xue_hua_audio/xue_hua_audio.dart';
import 'package:xue_hua_file_operations/xue_hua_file_operations.dart';

import '../models/audio_source_item.dart';

/// Shared state controller for audio playback.
/// 音频播放共享状态控制器。
class AudioPlayerController extends WireController {
  /// Creates and initializes the playback controller. / 创建并初始化播放控制器。
  AudioPlayerController() : _player = AudioPlayer() {
    autoDisposeAsync(_player.dispose);
    autoDisposeAsync(
      _player.onStateChanged.listen((value) => state.value = value).cancel,
    );
    autoDisposeAsync(
      _player.onPositionChanged
          .listen((value) => position.value = value)
          .cancel,
    );
    autoDisposeAsync(
      _player.onDurationChanged
          .listen((value) => duration.value = value)
          .cancel,
    );
    autoDisposeAsync(
      _player.onError
          .listen((err) => errorMessage.value = err.toString())
          .cancel,
    );
    refreshOutputDevices();
  }

  final AudioPlayer _player;

  /// Current player lifecycle state. / 当前播放状态。
  late final state = createSignal<PlayerState>(PlayerState.idle);

  /// Current playback position. / 当前播放进度。
  late final position = createSignal<Duration>(Duration.zero);

  /// Total audio duration, if known. / 音频总时长（未知为 null）。
  late final duration = createSignal<Duration?>(null);

  /// Output volume in `[0.0, 1.0]`. / 音量。
  late final volume = createSignal<double>(1.0);

  /// Playback speed (`> 0`). / 倍速。
  late final speed = createSignal<double>(1.0);

  /// Whether playback loops. / 是否循环播放。
  late final looping = createSignal<bool>(false);

  /// Currently selected audio source item. / 当前选中的音频项。
  late final currentItem = createSignal<AudioSourceItem?>(null);

  /// Available audio output devices. / 可用输出设备列表。
  late final outputDevices = createListSignal<AudioDevice>([]);

  /// Selected output device id (`null` = system default). / 当前输出设备 ID。
  late final selectedOutputDeviceId = createSignal<String?>(null);

  /// Latest user-facing error message, or `null`. / 最近一条错误信息。
  late final errorMessage = createSignal<String?>(null);

  /// Recently picked local audio files. / 最近选择的本地音频文件列表。
  late final pickedFiles = createListSignal<AudioSourceItem>([]);

  /// Whether a file picker dialog is currently open. / 是否正在选择文件。
  late final pickingFile = createSignal<bool>(false);

  /// Whether the player is currently playing. / 是否正在播放。
  late final isPlaying = createComputed(
    () => state.value == PlayerState.playing,
  );

  /// Whether playback controls can be used. / 是否已加载可播放音频。
  late final hasSource = createComputed(() => currentItem.value != null);

  /// Loads and starts playing [item]. / 加载并播放指定音频项。
  Future<void> playItem(AudioSourceItem item) async {
    errorMessage.value = null;
    currentItem.value = item;
    try {
      final loadedDuration = await _player.setSource(item.source);
      duration.value = loadedDuration;
      position.value = Duration.zero;
      await _player.play();
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    } catch (e) {
      errorMessage.value = '$e';
    }
  }

  /// Plays a local file path (for example, a newly recorded file).
  /// 播放本地文件路径（如刚录制的音频）。
  Future<void> playLocalFile(String path, {String? title}) async {
    final segments = path.split(RegExp(r'[/\\]'));
    final fileName = segments.isNotEmpty && segments.last.isNotEmpty
        ? segments.last
        : path;
    final item = AudioSourceItem(
      id: 'file-$path',
      title: title ?? fileName,
      subtitle: path,
      source: kIsWeb ? AudioSource.url(path) : AudioSource.file(path),
      isLocalFile: true,
    );
    await playItem(item);
  }

  /// Opens the system file picker via `xue_hua_file_operations` to select a
  /// local audio file and immediately plays it.
  /// 通过 `xue_hua_file_operations` 选择本地音频文件并立即播放。
  Future<bool> pickAndPlayLocalAudio() async {
    if (pickingFile.value) return false;
    pickingFile.value = true;
    errorMessage.value = null;
    try {
      final file = await XueHuaFileOperations.instance.pickFile(
        type: FileType.audio,
        withData: false,
      );
      if (file == null) return false;

      final AudioSource source;
      final String subtitle;
      if (kIsWeb) {
        final objectUrl = file.identifier;
        if (objectUrl == null || objectUrl.isEmpty) {
          errorMessage.value = 'Web 端无法获取选中音频的访问地址';
          return false;
        }
        source = AudioSource.url(objectUrl);
        subtitle = '${file.name} (${_formatBytes(file.size)})';
      } else {
        final localPath = file.path;
        if (localPath == null || localPath.isEmpty) {
          errorMessage.value = '无法获取本地文件路径';
          return false;
        }
        source = AudioSource.file(localPath);
        subtitle = localPath;
      }

      final item = AudioSourceItem(
        id: 'picked-${file.identifier ?? file.path ?? file.name}',
        title: file.name,
        subtitle: subtitle,
        source: source,
        isLocalFile: true,
      );
      final existingIndex = pickedFiles.value.indexWhere(
        (entry) => entry.id == item.id,
      );
      if (existingIndex >= 0) {
        final updated = [...pickedFiles.value]
          ..removeAt(existingIndex)
          ..insert(0, item);
        pickedFiles.value = updated;
      } else {
        pickedFiles.value = [item, ...pickedFiles.value];
      }
      await playItem(item);
      return true;
    } on FileOperationsException catch (e) {
      errorMessage.value = '文件选择失败 (${e.code}): ${e.message}';
      return false;
    } catch (e) {
      errorMessage.value = '文件选择失败: $e';
      return false;
    } finally {
      pickingFile.value = false;
    }
  }

  /// Loads and plays a remote network URL. / 加载并播放网络音频链接。
  Future<void> playUrl(String rawUrl) async {
    final trimmed = rawUrl.trim();
    if (trimmed.isEmpty) {
      errorMessage.value = '请输入有效的音频 URL';
      return;
    }
    final uri = Uri.tryParse(trimmed);
    if (uri == null || (!uri.isScheme('http') && !uri.isScheme('https'))) {
      errorMessage.value = '仅支持 http 或 https 音频链接';
      return;
    }
    final title =
        uri.pathSegments.isNotEmpty && uri.pathSegments.last.isNotEmpty
        ? uri.pathSegments.last
        : uri.host;
    final item = AudioSourceItem(
      id: 'url-$trimmed',
      title: title,
      subtitle: trimmed,
      source: AudioSource.url(trimmed),
    );
    await playItem(item);
  }

  /// Toggles between play and pause. / 切换播放与暂停。
  Future<void> togglePlayPause() async {
    errorMessage.value = null;
    try {
      if (state.value == PlayerState.playing) {
        await _player.pause();
      } else {
        await _player.play();
      }
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Stops playback and rewinds to zero. / 停止播放并重置进度。
  Future<void> stop() async {
    errorMessage.value = null;
    try {
      await _player.stop();
      position.value = Duration.zero;
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Seeks to [target]. / 跳转到指定播放位置。
  Future<void> seekTo(Duration target) async {
    errorMessage.value = null;
    try {
      await _player.seek(target);
      position.value = target;
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Updates output volume. / 设置音量。
  Future<void> setVolume(double value) async {
    final clamped = value.clamp(0.0, 1.0);
    volume.value = clamped;
    try {
      await _player.setVolume(clamped);
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Updates playback speed. / 设置倍速。
  Future<void> setSpeed(double value) async {
    speed.value = value;
    try {
      await _player.setSpeed(value);
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    } on ArgumentError catch (e) {
      errorMessage.value = '$e';
    }
  }

  /// Toggles looping mode. / 切换循环播放。
  Future<void> setLooping(bool enabled) async {
    looping.value = enabled;
    try {
      await _player.setLooping(enabled);
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Refreshes available audio output devices. / 刷新输出设备列表。
  Future<void> refreshOutputDevices() async {
    try {
      final devices = await AudioPlayer.listOutputDevices();
      final current = await _player.getOutputDevice();
      outputDevices.value = devices;
      selectedOutputDeviceId.value = current?.id;
    } on AudioError {
      // Device enumeration may be unavailable on some targets.
    }
  }

  /// Selects an audio output device (`null` = system default). / 切换输出设备。
  Future<void> selectOutputDevice(String? deviceId) async {
    errorMessage.value = null;
    try {
      await _player.setOutputDevice(deviceId);
      selectedOutputDeviceId.value = deviceId;
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Clears the visible error message. / 清除错误提示。
  void clearError() {
    errorMessage.value = null;
  }

  String _formatBytes(int bytes) {
    if (bytes < 1024) return '$bytes B';
    if (bytes < 1024 * 1024) return '${(bytes / 1024).toStringAsFixed(1)} KB';
    return '${(bytes / (1024 * 1024)).toStringAsFixed(1)} MB';
  }
}
