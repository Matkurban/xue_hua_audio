import 'package:material_ui/material_ui.dart';
import 'package:signal_wire/signal_wire.dart';
import 'package:xue_hua_audio/xue_hua_audio.dart';

import '../../controllers/audio_recorder_controller.dart';
import '../../models/visualizer_preset.dart';

/// Gallery page rendering all 16 custom live recording visualizers in parallel
/// using the shared [WaveformController].
/// 16 款创新录音可视化组件全景画廊页，共用同一个 [WaveformController] 实时驱动。
class VisualizerGalleryPage extends WireView<AudioRecorderController> {
  /// Creates the visualizer gallery page. / 创建可视化全景画廊页。
  const VisualizerGalleryPage({super.key});

  @override
  Widget build(BuildContext context) {
    final controller = controllerOf(context, listen: false);
    final scheme = Theme.of(context).colorScheme;
    final gradient = LinearGradient(
      colors: [scheme.primary, scheme.tertiary],
    );
    final customPresets = VisualizerPreset.all.skip(1).toList();

    return Scaffold(
      appBar: AppBar(title: const Text('16 款可视化画廊')),
      body: SignalBuilder(
        builder: (context) {
          final selectedType = controller.visualizerType.value;
          return GridView.builder(
            key: const ValueKey('visualizer-gallery-grid'),
            padding: const EdgeInsets.all(16),
            gridDelegate: const SliverGridDelegateWithMaxCrossAxisExtent(
              maxCrossAxisExtent: 260,
              mainAxisSpacing: 12,
              crossAxisSpacing: 12,
              childAspectRatio: 1.8,
            ),
            itemCount: customPresets.length,
            itemBuilder: (context, index) {
              final preset = customPresets[index];
              final isSelected = selectedType == preset.type;
              return InkWell(
                borderRadius: BorderRadius.circular(12),
                onTap: () => controller.selectVisualizer(preset.type),
                child: Container(
                  padding: const EdgeInsets.all(10),
                  decoration: BoxDecoration(
                    color: scheme.surfaceContainerHigh,
                    borderRadius: BorderRadius.circular(12),
                    border: isSelected
                        ? Border.all(color: scheme.primary, width: 1.5)
                        : null,
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Row(
                        children: [
                          Icon(preset.icon, size: 15, color: scheme.primary),
                          const SizedBox(width: 6),
                          Expanded(
                            child: Text(
                              '${preset.title} · ${preset.subtitle}',
                              style: Theme.of(context).textTheme.labelSmall,
                              overflow: TextOverflow.ellipsis,
                            ),
                          ),
                        ],
                      ),
                      const SizedBox(height: 6),
                      Expanded(
                        child: RecordingVisualizer(
                          type: preset.type,
                          controller: controller.waveformController,
                          height: 64,
                          gradient: gradient,
                        ),
                      ),
                    ],
                  ),
                ),
              );
            },
          );
        },
      ),
    );
  }
}
