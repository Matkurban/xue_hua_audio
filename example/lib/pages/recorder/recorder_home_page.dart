import 'package:material_ui/material_ui.dart';
import 'package:signal_wire/signal_wire.dart';
import 'package:xue_hua_adaptive_sliding_layout/xue_hua_adaptive_sliding_layout.dart';
import 'package:xue_hua_audio/xue_hua_audio.dart';

import '../../controllers/audio_player_controller.dart';
import '../../controllers/audio_recorder_controller.dart';
import '../../models/visualizer_preset.dart';
import '../../router/app_router.dart';
import '../widgets/device_selector.dart';
import '../widgets/error_banner.dart';
import '../widgets/status_badge.dart';

/// Primary recording page with live visualizer preview, 17 visualizer presets,
/// encoder selection, input device routing, and transport controls.
/// 录音机主页面：包含实时可视化预览、17 种可视化预设、编码器选择、输入设备切换与录播控制。
class RecorderHomePage extends WireView<AudioRecorderController> {
  /// Creates the recorder home page. / 创建录音机首页。
  const RecorderHomePage({super.key});

  @override
  Widget build(BuildContext context) {
    final controller = controllerOf(context, listen: false);
    final playerController = Wire.find<AudioPlayerController>();
    final scheme = Theme.of(context).colorScheme;
    final gradient = LinearGradient(
      colors: [scheme.primary, scheme.tertiary],
    );

    return Scaffold(
      appBar: AppBar(
        title: const Text('录音机 Recorder'),
        actions: [
          SignalBuilder(
            builder: (context) => Padding(
              padding: const EdgeInsets.only(right: 12),
              child: StatusBadge(
                label: controller.state.value.name,
                highlighted: controller.isActive.value,
              ),
            ),
          ),
        ],
      ),
      body: ListView(
        padding: const EdgeInsets.all(16),
        children: [
          SignalBuilder(
            builder: (context) {
              final error = controller.errorMessage.value;
              if (error == null) return const SizedBox.shrink();
              return Padding(
                padding: const EdgeInsets.only(bottom: 12),
                child: ErrorBanner(
                  message: error,
                  onDismiss: controller.clearError,
                ),
              );
            },
          ),
          SignalBuilder(
            builder: (context) {
              final activeType = controller.visualizerType.value;
              final amp = controller.amplitude.value;
              return Card(
                child: Padding(
                  padding: const EdgeInsets.all(16),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Row(
                        children: [
                          Expanded(
                            child: Text(
                              '实时振幅 ${amp.current.toStringAsFixed(1)} dBFS'
                              ' (峰值 ${amp.max.toStringAsFixed(1)})',
                              style: Theme.of(context).textTheme.labelMedium,
                            ),
                          ),
                          TextButton.icon(
                            key: const ValueKey('toggle-visualizer-gallery'),
                            onPressed: () => AdaptiveRouter.of(
                              context,
                            ).pushNamed(AppRouter.recorderGallery),
                            icon: const Icon(Icons.grid_view, size: 16),
                            label: const Text('16 款全景画廊'),
                          ),
                        ],
                      ),
                      const SizedBox(height: 12),
                      SizedBox(
                        key: const ValueKey('live-waveform'),
                        height: 120,
                        width: double.infinity,
                        child: RecordingVisualizer(
                          type: activeType,
                          controller: controller.waveformController,
                          waveformStyle: controller.waveformStyle.value,
                          height: 120,
                          gradient: gradient,
                        ),
                      ),
                      if (activeType == RecordingVisualizerType.waveform) ...[
                        const SizedBox(height: 12),
                        SegmentedButton<WaveformStyle>(
                          segments: const [
                            ButtonSegment(
                              value: WaveformStyle.bars,
                              label: Text('Bars'),
                            ),
                            ButtonSegment(
                              value: WaveformStyle.line,
                              label: Text('Line'),
                            ),
                            ButtonSegment(
                              value: WaveformStyle.filled,
                              label: Text('Filled'),
                            ),
                          ],
                          selected: {controller.waveformStyle.value},
                          onSelectionChanged: (selection) {
                            if (selection.isNotEmpty) {
                              controller.selectWaveformStyle(selection.first);
                            }
                          },
                        ),
                      ],
                    ],
                  ),
                ),
              );
            },
          ),
          const SizedBox(height: 16),
          SignalBuilder(
            builder: (context) {
              final active = controller.isActive.value;
              final paused = controller.isPaused.value;
              final lastPath = controller.lastRecordingPath.value;
              return Wrap(
                spacing: 8,
                runSpacing: 8,
                alignment: WrapAlignment.center,
                children: [
                  FilledButton.icon(
                    key: const ValueKey('rec-start'),
                    onPressed: active ? null : controller.startRecording,
                    icon: const Icon(Icons.fiber_manual_record),
                    label: const Text('开始录音'),
                  ),
                  FilledButton.tonalIcon(
                    key: const ValueKey('rec-pause-resume'),
                    onPressed: active ? controller.togglePauseResume : null,
                    icon: Icon(paused ? Icons.play_arrow : Icons.pause),
                    label: Text(paused ? '继续' : '暂停'),
                  ),
                  OutlinedButton.icon(
                    key: const ValueKey('rec-stop'),
                    onPressed: active ? controller.stopRecording : null,
                    icon: const Icon(Icons.stop),
                    label: const Text('停止保存'),
                  ),
                  TextButton.icon(
                    key: const ValueKey('rec-cancel'),
                    onPressed: active ? controller.cancelRecording : null,
                    icon: const Icon(Icons.delete_outline),
                    label: const Text('取消'),
                  ),
                  if (lastPath != null && !active)
                    FilledButton.tonalIcon(
                      key: const ValueKey('rec-play'),
                      onPressed: () {
                        playerController.playLocalFile(
                          lastPath,
                          title: '最近一次录音',
                        );
                      },
                      icon: const Icon(Icons.play_circle_outline),
                      label: const Text('回放录音'),
                    ),
                ],
              );
            },
          ),
          const SizedBox(height: 16),
          SignalBuilder(
            builder: (context) => DeviceSelector(
              label: 'Input device / 输入设备',
              devices: controller.inputDevices.value,
              selectedId: controller.selectedInputDeviceId.value,
              enabled: !controller.isActive.value,
              onSelected: controller.selectInputDevice,
              onRefresh: controller.refreshInputDevices,
            ),
          ),
          const SizedBox(height: 16),
          Text('录音编码格式', style: Theme.of(context).textTheme.titleSmall),
          const SizedBox(height: 8),
          SignalBuilder(
            builder: (context) => SegmentedButton<AudioEncoder>(
              segments: const [
                ButtonSegment(value: AudioEncoder.wav, label: Text('WAV')),
                ButtonSegment(value: AudioEncoder.aacLc, label: Text('AAC')),
                ButtonSegment(value: AudioEncoder.opus, label: Text('Opus')),
              ],
              selected: {controller.encoder.value},
              onSelectionChanged: controller.isActive.value
                  ? null
                  : (selection) {
                      if (selection.isNotEmpty) {
                        controller.selectEncoder(selection.first);
                      }
                    },
            ),
          ),
          const SizedBox(height: 16),
          Text('可视化预设（17 款）', style: Theme.of(context).textTheme.titleSmall),
          const SizedBox(height: 8),
          SignalBuilder(
            builder: (context) {
              final selected = controller.visualizerType.value;
              return Wrap(
                spacing: 8,
                runSpacing: 8,
                children: [
                  for (final preset in VisualizerPreset.all)
                    ChoiceChip(
                      key: ValueKey('vis-${preset.type.name}'),
                      avatar: Icon(preset.icon, size: 16),
                      label: Text(preset.title),
                      selected: selected == preset.type,
                      onSelected: (_) =>
                          controller.selectVisualizer(preset.type),
                    ),
                ],
              );
            },
          ),
        ],
      ),
    );
  }
}
