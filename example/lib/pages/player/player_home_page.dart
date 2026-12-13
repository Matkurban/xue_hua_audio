import 'package:material_ui/material_ui.dart';
import 'package:signal_wire/signal_wire.dart';
import 'package:xue_hua_adaptive_sliding_layout/xue_hua_adaptive_sliding_layout.dart';

import '../../controllers/audio_player_controller.dart';
import '../../models/audio_source_item.dart';
import '../../router/app_router.dart';
import '../widgets/device_selector.dart';
import '../widgets/error_banner.dart';
import '../widgets/status_badge.dart';

/// Primary playback page listing built-in assets, local file picker, network
/// URL input, and output device routing.
/// 播放器主页面：提供内置音频、本地文件选择、网络 URL 输入与输出设备切换。
class PlayerHomePage extends StatefulWidget {
  /// Creates the player home page. / 创建播放器首页。
  const PlayerHomePage({super.key});

  @override
  State<PlayerHomePage> createState() => _PlayerHomePageState();
}

class _PlayerHomePageState extends State<PlayerHomePage> {
  final TextEditingController _urlController = TextEditingController();

  @override
  void dispose() {
    _urlController.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final controller = Wire.find<AudioPlayerController>();
    return Scaffold(
      appBar: AppBar(
        title: const Text('播放器 Player'),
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
              final current = controller.currentItem.value;
              final playing = controller.isPlaying.value;
              return Card(
                margin: const EdgeInsets.only(bottom: 16),
                child: ListTile(
                  leading: Icon(
                    playing ? Icons.graphic_eq : Icons.music_note_outlined,
                    color: Theme.of(context).colorScheme.primary,
                  ),
                  title: Text(
                    current?.title ?? '尚未选择音频',
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                  ),
                  subtitle: Text(
                    current?.subtitle ?? '点击下方内置音频或选择本地文件开始播放',
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                  ),
                  trailing: FilledButton.tonalIcon(
                    key: const ValueKey('open-player-controls'),
                    onPressed: () => AdaptiveRouter.of(
                      context,
                    ).pushNamed(AppRouter.playerControls),
                    icon: const Icon(Icons.tune, size: 18),
                    label: const Text('控制面板'),
                  ),
                ),
              );
            },
          ),
          SignalBuilder(
            builder: (context) => DeviceSelector(
              label: 'Output device / 输出设备',
              devices: controller.outputDevices.value,
              selectedId: controller.selectedOutputDeviceId.value,
              enabled: true,
              onSelected: controller.selectOutputDevice,
              onRefresh: controller.refreshOutputDevices,
            ),
          ),
          const SizedBox(height: 16),
          Row(
            children: [
              Expanded(
                child: Text(
                  '本地音频文件',
                  style: Theme.of(context).textTheme.titleSmall,
                ),
              ),
              SignalBuilder(
                builder: (context) => FilledButton.icon(
                  key: const ValueKey('pick-local-audio'),
                  onPressed: controller.pickingFile.value
                      ? null
                      : () async {
                          final picked = await controller
                              .pickAndPlayLocalAudio();
                          if (picked && context.mounted) {
                            AdaptiveRouter.of(
                              context,
                            ).pushNamed(AppRouter.playerControls);
                          }
                        },
                  icon: const Icon(Icons.folder_open, size: 18),
                  label: Text(
                    controller.pickingFile.value ? '选择中...' : '选择本地音频',
                  ),
                ),
              ),
            ],
          ),
          SignalBuilder(
            builder: (context) {
              final files = controller.pickedFiles.value;
              final currentId = controller.currentItem.value?.id;
              if (files.isEmpty) {
                return Padding(
                  padding: const EdgeInsets.symmetric(vertical: 8),
                  child: Text(
                    '支持 MP3、WAV、M4A、OGG、FLAC 等常见本地音频文件',
                    style: Theme.of(context).textTheme.bodySmall?.copyWith(
                      color: Theme.of(context).colorScheme.onSurfaceVariant,
                    ),
                  ),
                );
              }
              return Column(
                children: [
                  const SizedBox(height: 8),
                  for (final item in files)
                    _AudioSourceTile(
                      item: item,
                      selected: item.id == currentId,
                      onTap: () {
                        controller.playItem(item);
                        AdaptiveRouter.of(
                          context,
                        ).pushNamed(AppRouter.playerControls);
                      },
                    ),
                ],
              );
            },
          ),
          const SizedBox(height: 16),
          Text('内置示例音频', style: Theme.of(context).textTheme.titleSmall),
          const SizedBox(height: 8),
          SignalBuilder(
            builder: (context) {
              final currentId = controller.currentItem.value?.id;
              return Column(
                children: [
                  for (final item in AudioSourceItem.builtInAssets)
                    _AudioSourceTile(
                      item: item,
                      selected: item.id == currentId,
                      onTap: () {
                        controller.playItem(item);
                        AdaptiveRouter.of(
                          context,
                        ).pushNamed(AppRouter.playerControls);
                      },
                    ),
                ],
              );
            },
          ),
          const SizedBox(height: 16),
          Text('网络音频 URL', style: Theme.of(context).textTheme.titleSmall),
          const SizedBox(height: 8),
          Row(
            children: [
              Expanded(
                child: TextField(
                  key: const ValueKey('player-url-input'),
                  controller: _urlController,
                  decoration: const InputDecoration(
                    hintText: 'https://example.com/audio.mp3',
                    prefixIcon: Icon(Icons.link),
                  ),
                  onSubmitted: (value) {
                    controller.playUrl(value);
                    AdaptiveRouter.of(
                      context,
                    ).pushNamed(AppRouter.playerControls);
                  },
                ),
              ),
              const SizedBox(width: 8),
              FilledButton(
                key: const ValueKey('player-url-play'),
                onPressed: () {
                  controller.playUrl(_urlController.text);
                  AdaptiveRouter.of(
                    context,
                  ).pushNamed(AppRouter.playerControls);
                },
                child: const Text('播放'),
              ),
            ],
          ),
        ],
      ),
    );
  }
}

class _AudioSourceTile extends StatelessWidget {
  const _AudioSourceTile({
    required this.item,
    required this.selected,
    required this.onTap,
  });

  final AudioSourceItem item;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    return Card(
      margin: const EdgeInsets.only(bottom: 8),
      color: selected ? scheme.secondaryContainer : null,
      child: ListTile(
        key: ValueKey(item.id),
        leading: Icon(
          item.isLocalFile ? Icons.audio_file : Icons.library_music,
          color: selected ? scheme.onSecondaryContainer : scheme.primary,
        ),
        title: Text(
          item.title,
          maxLines: 1,
          overflow: TextOverflow.ellipsis,
        ),
        subtitle: Text(
          item.subtitle,
          maxLines: 1,
          overflow: TextOverflow.ellipsis,
        ),
        trailing: Icon(
          selected ? Icons.equalizer : Icons.play_arrow,
          color: selected ? scheme.onSecondaryContainer : scheme.primary,
        ),
        onTap: onTap,
      ),
    );
  }
}
