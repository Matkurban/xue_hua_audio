import 'package:material_ui/material_ui.dart';

/// Compact status chip shared across playback and recording screens.
/// 播放与录音页面共用的紧凑状态徽章组件。
class StatusBadge extends StatelessWidget {
  /// Creates a status badge. / 创建状态徽章。
  const StatusBadge({
    super.key,
    required this.label,
    required this.highlighted,
  });

  /// Status text (e.g. `playing`, `recording`, `idle`). / 状态文本。
  final String label;

  /// Whether the badge represents an active state. / 是否为活跃状态。
  final bool highlighted;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    return Chip(
      visualDensity: VisualDensity.compact,
      backgroundColor: highlighted
          ? scheme.primaryContainer
          : scheme.surfaceContainerHigh,
      label: Text(
        label,
        style: Theme.of(context).textTheme.labelMedium?.copyWith(
          color: highlighted ? scheme.onPrimaryContainer : scheme.onSurface,
        ),
      ),
    );
  }
}
