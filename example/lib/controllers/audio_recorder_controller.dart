import 'package:flutter/foundation.dart';
import 'package:path_provider/path_provider.dart';
import 'package:signal_wire/signal_wire.dart';
import 'package:xue_hua_audio/xue_hua_audio.dart';

/// Shared state controller for audio recording and live visualizers.
/// 音频录制与实时可视化共享状态控制器。
class AudioRecorderController extends WireController {
  /// Creates and initializes the recording controller. / 创建并初始化录音控制器。
  AudioRecorderController()
    : _recorder = AudioRecorder(),
      waveformController = WaveformController() {
    autoDispose(waveformController.dispose);
    autoDisposeAsync(_recorder.dispose);
    autoDisposeAsync(
      _recorder.onStateChanged.listen((value) {
        state.value = value;
        waveformController.active = value == RecorderState.recording;
      }).cancel,
    );
    autoDisposeAsync(
      _recorder.onAmplitudeChanged.listen((amp) {
        amplitude.value = amp;
        waveformController.addDb(amp.current);
      }).cancel,
    );
    autoDisposeAsync(
      _recorder.onError
          .listen((err) => errorMessage.value = err.toString())
          .cancel,
    );
    refreshInputDevices();
  }

  final AudioRecorder _recorder;

  /// Shared live waveform controller bound to all 17 visualizers.
  /// 绑定到全部 17 种可视化组件的共享波形控制器。
  final WaveformController waveformController;

  /// Current recorder lifecycle state. / 当前录音状态。
  late final state = createSignal<RecorderState>(RecorderState.idle);

  /// Latest amplitude reading in dBFS. / 最新振幅读数（dBFS）。
  late final amplitude = createSignal<Amplitude>(
    const Amplitude(current: -160, max: -160),
  );

  /// Selected output encoder. / 选中的录音编码格式。
  late final encoder = createSignal<AudioEncoder>(AudioEncoder.wav);

  /// Active visualizer preset type. / 当前选中的可视化组件类型。
  late final visualizerType = createSignal<RecordingVisualizerType>(
    RecordingVisualizerType.waveform,
  );

  /// Classic [AudioWaveform] rendering style. / 经典波形绘制样式。
  late final waveformStyle = createSignal<WaveformStyle>(WaveformStyle.bars);

  /// Available audio input devices. / 可用输入设备列表。
  late final inputDevices = createListSignal<AudioDevice>([]);

  /// Selected input device id (`null` = system default). / 当前输入设备 ID。
  late final selectedInputDeviceId = createSignal<String?>(null);

  /// Path or URL of the last completed recording. / 最近一次完成的录音路径。
  late final lastRecordingPath = createSignal<String?>(null);

  /// Latest user-facing error message. / 最近一条错误信息。
  late final errorMessage = createSignal<String?>(null);

  /// Whether recording is active (recording or paused). / 是否处于录音中或已暂停。
  late final isActive = createComputed(
    () =>
        state.value == RecorderState.recording ||
        state.value == RecorderState.paused,
  );

  /// Whether recording is currently paused. / 是否处于暂停状态。
  late final isPaused = createComputed(
    () => state.value == RecorderState.paused,
  );

  /// Starts a new recording session. / 开始录音。
  Future<void> startRecording() async {
    errorMessage.value = null;
    try {
      final permitted = await _recorder.hasPermission();
      if (!permitted) {
        errorMessage.value = '未授予麦克风权限，请在系统设置中开启';
        return;
      }
      waveformController.clear();
      final selectedEncoder = encoder.value;
      final path = await _buildOutputPath(selectedEncoder);
      await _recorder.start(
        RecordConfig(
          encoder: selectedEncoder,
          deviceId: selectedInputDeviceId.value,
        ),
        path: path,
      );
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    } catch (e) {
      errorMessage.value = '$e';
    }
  }

  /// Toggles between paused and recording. / 切换暂停与恢复录音。
  Future<void> togglePauseResume() async {
    errorMessage.value = null;
    try {
      if (state.value == RecorderState.paused) {
        await _recorder.resume();
      } else if (state.value == RecorderState.recording) {
        await _recorder.pause();
      }
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Stops recording and saves the output path. / 停止录音并保存文件路径。
  Future<String?> stopRecording() async {
    errorMessage.value = null;
    try {
      final path = await _recorder.stop();
      if (path != null && path.isNotEmpty) {
        lastRecordingPath.value = path;
      }
      return path;
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
      return null;
    }
  }

  /// Cancels recording and discards the file. / 取消录音并丢弃文件。
  Future<void> cancelRecording() async {
    errorMessage.value = null;
    try {
      await _recorder.cancel();
      waveformController.clear();
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Refreshes available audio input devices. / 刷新输入设备列表。
  Future<void> refreshInputDevices() async {
    try {
      final devices = await _recorder.listInputDevices();
      final current = await _recorder.getInputDevice();
      inputDevices.value = devices;
      selectedInputDeviceId.value = current?.id;
    } on AudioError {
      // Device enumeration may be unavailable on some targets.
    }
  }

  /// Selects an audio input device (`null` = system default). / 切换输入设备。
  Future<void> selectInputDevice(String? deviceId) async {
    errorMessage.value = null;
    try {
      await _recorder.setInputDevice(deviceId);
      selectedInputDeviceId.value = deviceId;
    } on AudioError catch (e) {
      errorMessage.value = '${e.code}: ${e.message}';
    }
  }

  /// Updates the active visualizer preset. / 切换可视化组件类型。
  void selectVisualizer(RecordingVisualizerType type) {
    visualizerType.value = type;
  }

  /// Updates the classic waveform rendering style. / 切换经典波形样式。
  void selectWaveformStyle(WaveformStyle style) {
    waveformStyle.value = style;
  }

  /// Updates the selected recording encoder. / 切换录音编码器。
  void selectEncoder(AudioEncoder value) {
    encoder.value = value;
  }

  /// Clears the visible error message. / 清除错误提示。
  void clearError() {
    errorMessage.value = null;
  }

  Future<String> _buildOutputPath(AudioEncoder selectedEncoder) async {
    final ext = switch (selectedEncoder) {
      AudioEncoder.wav => 'wav',
      AudioEncoder.aacLc => 'm4a',
      AudioEncoder.opus => 'ogg',
    };
    final timestamp = DateTime.now().millisecondsSinceEpoch;
    if (kIsWeb) {
      return 'recording_$timestamp.$ext';
    }
    final dir = await getTemporaryDirectory();
    if (!await dir.exists()) {
      await dir.create(recursive: true);
    }
    return '${dir.path}/xue_hua_rec_$timestamp.$ext';
  }
}
