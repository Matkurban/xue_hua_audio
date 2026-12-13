import 'package:material_ui/material_ui.dart';
import 'package:signal_wire/signal_wire.dart';
import 'package:xue_hua_audio/xue_hua_audio.dart';

import '../../controllers/audio_player_controller.dart';
import '../widgets/error_banner.dart';
import '../widgets/status_badge.dart';

/// Detail page providing transport controls, seek bar, volume, playback speed,
/// and looping toggles.
/// 播放控制详情页：提供播放/暂停、停止、进度拖动、音量、倍速与循环开关。
class PlayerControlsPage extends WireView<AudioPlayerController> {
  /// Creates the playback controls page. / 创建播放控制页。
  const PlayerControlsPage({super.key});

  static const List<double> _speedOptions = [0.5, 0.75, 1.0, 1.25, 1.5, 2.0];

  String _formatDuration(Duration? duration) {
    if (duration == null) return '--:--';
    final totalSeconds = duration.inSeconds.clamp(0, 359999);
    final minutes = (totalSeconds ~/ 60).toString().padLeft(2, '0');
    final seconds = (totalSeconds % 60).toString().padLeft(2, '0');
    return '$minutes:$seconds';
  }

  @override
  Widget build(BuildContext context) {
    final controller = controllerOf(context, listen: false);
    return Scaffold(
      appBar: AppBar(
        title: const Text('播放控制'),
        actions: [
          SignalBuilder(
            builder: (context) => Padding(
              padding: const EdgeInsets.only(right: 12),
              child: StatusBadge(
                label: controller.state.value.name,
                highlighted: controller.isPlaying.value,
              ),
            ),
          ),
        ],
      ),
      body: ListView(
        padding: const EdgeInsets.all(20),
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
              final item = controller.currentItem.value;
              final scheme = Theme.of(context).colorScheme;
              return Card(
                child: Padding(
                  padding: const EdgeInsets.all(20),
                  child: Column(
                    children: [
                      Container(
                        width: 64,
                        height: 64,
                        decoration: BoxDecoration(
                          color: scheme.primaryContainer,
                          shape: BoxShape.circle,
                        ),
                        child: Icon(
                          controller.isPlaying.value
                              ? Icons.graphic_eq
                              : Icons.audiotrack,
                          size: 32,
                          color: scheme.onPrimaryContainer,
                        ),
                      ),
                      const SizedBox(height: 12),
                      Text(
                        item?.title ?? '尚未加载音频',
                        style: Theme.of(context).textTheme.titleMedium,
                        textAlign: TextAlign.center,
                      ),
                      const SizedBox(height: 4),
                      Text(
                        item?.subtitle ?? '请先在播放列表页选择音频来源',
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: scheme.onSurfaceVariant,
                        ),
                        textAlign: TextAlign.center,
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                      ),
                    ],
                  ),
                ),
              );
            },
          ),
          const SizedBox(height: 16),
          SignalBuilder(
            builder: (context) {
              final pos = controller.position.value;
              final dur = controller.duration.value;
              final maxMs = (dur?.inMilliseconds ?? 0).toDouble();
              final currentMs = pos.inMilliseconds
                  .toDouble()
                  .clamp(0.0, maxMs > 0 ? maxMs : 1.0);
              return Column(
                children: [
                  Slider(
                    value: maxMs > 0 ? currentMs : 0,
                    max: maxMs > 0 ? maxMs : 1,
                    onChanged: maxMs > 0
                        ? (value) => controller.seekTo(
                            Duration(milliseconds: value.round()),
                          )
                        : null,
                  ),
                  Padding(
                    padding: const EdgeInsets.symmetric(horizontal: 12),
                    child: Row(
                      mainAxisAlignment: MainAxisAlignment.spaceBetween,
                      children: [
                        Text(_formatDuration(pos)),
                        Text(_formatDuration(dur)),
                      ],
                    ),
                  ),
                ],
              );
            },
          ),
          const SizedBox(height: 16),
          SignalBuilder(
            builder: (context) {
              final enabled = controller.hasSource.value;
              final playing = controller.state.value == PlayerState.playing;
              return Row(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  FilledButton.icon(
                    key: const ValueKey('player-play-pause'),
                    onPressed: enabled ? controller.togglePlayPause : null,
                    icon: Icon(playing ? Icons.pause : Icons.play_arrow),
                    label: Text(playing ? '暂停' : '播放'),
                  ),
                  const SizedBox(width: 12),
                  OutlinedButton.icon(
                    key: const ValueKey('player-stop'),
                    onPressed: enabled ? controller.stop : null,
                    icon: const Icon(Icons.stop),
                    label: const Text('停止'),
                  ),
                ],
              );
            },
          ),
          const SizedBox(height: 24),
          Text('音量', style: Theme.of(context).textTheme.titleSmall),
          SignalBuilder(
            builder: (context) => Row(
              children: [
                const Icon(Icons.volume_down, size: 20),
                Expanded(
                  child: Slider(
                    value: controller.volume.value,
                    onChanged: controller.setVolume,
                  ),
                ),
                Text('${(controller.volume.value * 100).round()}%'),
              ],
            ),
          ),
          const SizedBox(height: 12),
          Text('倍速', style: Theme.of(context).textTheme.titleSmall),
          const SizedBox(height: 8),
          SignalBuilder(
            builder: (context) => Wrap(
              spacing: 8,
              runSpacing: 8,
              children: [
                for (final option in _speedOptions)
                  ChoiceChip(
                    label: Text('${option}x'),
                    selected: controller.speed.value == option,
                    onSelected: (_) => controller.setSpeed(option),
                  ),
              ],
            ),
          ),
          const SizedBox(height: 16),
          SignalBuilder(
            builder: (context) => SwitchListTile(
              contentPadding: EdgeInsets.zero,
              title: const Text('循环播放'),
              subtitle: const Text('播放结束后自动从头循环'),
              value: controller.looping.value,
              onChanged: controller.setLooping,
            ),
          ),
        ],
      ),
    );
  }
}
