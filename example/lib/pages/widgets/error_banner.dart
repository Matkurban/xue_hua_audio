import 'package:material_ui/material_ui.dart';

/// Dismissible error banner shared across player and recorder pages.
/// 播放器与录音机页面共用的可关闭错误提示横幅。
class ErrorBanner extends StatelessWidget {
  /// Creates an error banner. / 创建错误横幅。
  const ErrorBanner({
    super.key,
    required this.message,
    required this.onDismiss,
  });

  /// Error text to display. / 要展示的错误信息。
  final String message;

  /// Callback invoked when the close button is tapped. / 关闭回调。
  final VoidCallback onDismiss;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
      decoration: BoxDecoration(
        color: scheme.errorContainer,
        borderRadius: BorderRadius.circular(10),
      ),
      child: Row(
        children: [
          Icon(Icons.error_outline, size: 18, color: scheme.onErrorContainer),
          const SizedBox(width: 8),
          Expanded(
            child: Text(
              message,
              style: Theme.of(
                context,
              ).textTheme.bodySmall?.copyWith(color: scheme.onErrorContainer),
            ),
          ),
          IconButton(
            visualDensity: VisualDensity.compact,
            tooltip: '关闭提示',
            onPressed: onDismiss,
            icon: Icon(Icons.close, size: 16, color: scheme.onErrorContainer),
          ),
        ],
      ),
    );
  }
}
