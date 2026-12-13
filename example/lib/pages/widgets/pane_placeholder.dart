import 'package:material_ui/material_ui.dart';

/// Empty-state placeholder displayed in the secondary pane on wide screens.
/// 宽屏双栏模式下右侧详情面板为空时显示的占位组件。
class PanePlaceholder extends StatelessWidget {
  /// Creates a secondary-pane placeholder. / 创建副栏占位组件。
  const PanePlaceholder({
    super.key,
    required this.icon,
    required this.title,
    required this.subtitle,
  });

  /// Centered icon. / 居中图标。
  final IconData icon;

  /// Primary prompt text. / 主提示文案。
  final String title;

  /// Secondary guidance text. / 辅助说明文案。
  final String subtitle;

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    final scheme = theme.colorScheme;
    return Scaffold(
      body: Center(
        child: Padding(
          padding: const EdgeInsets.all(32),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              Container(
                width: 64,
                height: 64,
                decoration: BoxDecoration(
                  color: scheme.surfaceContainerHigh,
                  shape: BoxShape.circle,
                ),
                child: Icon(icon, size: 32, color: scheme.primary),
              ),
              const SizedBox(height: 16),
              Text(
                title,
                style: theme.textTheme.titleMedium,
                textAlign: TextAlign.center,
              ),
              const SizedBox(height: 8),
              Text(
                subtitle,
                style: theme.textTheme.bodySmall?.copyWith(
                  color: scheme.onSurfaceVariant,
                ),
                textAlign: TextAlign.center,
              ),
            ],
          ),
        ),
      ),
    );
  }
}
