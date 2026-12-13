import 'package:material_ui/material_ui.dart';
import 'package:xue_hua_audio/xue_hua_audio.dart';

/// Shared audio input/output device selector row used by both player and
/// recorder pages.
/// 播放器与录音机页面共用的音频输入/输出设备选择组件。
class DeviceSelector extends StatelessWidget {
  /// Creates a device selector. / 创建设备选择器。
  const DeviceSelector({
    super.key,
    required this.label,
    required this.devices,
    required this.selectedId,
    required this.enabled,
    required this.onSelected,
    required this.onRefresh,
  });

  /// Field label (e.g. "Output device / 输出设备"). / 字段标签。
  final String label;

  /// Available audio devices. / 可用设备列表。
  final List<AudioDevice> devices;

  /// Currently selected device ID, or `null` for system default. / 当前设备 ID。
  final String? selectedId;

  /// Whether selection changes are allowed. / 是否允许切换。
  final bool enabled;

  /// Called when the user selects a device (`null` = system default). / 选择回调。
  final ValueChanged<String?> onSelected;

  /// Called when the refresh button is tapped. / 刷新设备列表回调。
  final VoidCallback onRefresh;

  @override
  Widget build(BuildContext context) {
    final validSelection = devices.any((d) => d.id == selectedId)
        ? selectedId
        : null;
    return Row(
      children: [
        Expanded(
          child: DropdownButtonFormField<String?>(
            initialValue: validSelection,
            isExpanded: true,
            decoration: InputDecoration(
              labelText: label,
              contentPadding: const EdgeInsets.symmetric(
                horizontal: 12,
                vertical: 10,
              ),
            ),
            items: [
              const DropdownMenuItem<String?>(
                value: null,
                child: Text('系统默认 (Default)'),
              ),
              for (final device in devices)
                DropdownMenuItem<String?>(
                  value: device.id,
                  child: Text(
                    device.label,
                    overflow: TextOverflow.ellipsis,
                  ),
                ),
            ],
            onChanged: enabled ? onSelected : null,
          ),
        ),
        const SizedBox(width: 8),
        IconButton(
          tooltip: '刷新设备列表',
          onPressed: onRefresh,
          icon: const Icon(Icons.refresh),
        ),
      ],
    );
  }
}
