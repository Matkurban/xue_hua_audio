import 'package:material_ui/material_ui.dart';
import 'package:xue_hua_adaptive_sliding_layout/xue_hua_adaptive_sliding_layout.dart';

/// Responsive shell navigation bar/rail for switching between Player and
/// Recorder branches.
/// 在紧凑屏显示底部导航栏、在宽屏显示左侧导航栏的自适应外壳组件。
class AppShell extends StatelessWidget {
  /// Creates the adaptive app shell. / 创建自适应外壳。
  const AppShell({
    super.key,
    required this.shell,
    required this.child,
  });

  /// Adaptive shell state from [AdaptiveShellRoute]. / 自适应外壳状态。
  final AdaptiveShellState shell;

  /// Active branch content. / 当前分支内容。
  final Widget child;

  @override
  Widget build(BuildContext context) {
    if (shell.isCompact) {
      return Scaffold(
        body: child,
        bottomNavigationBar: NavigationBar(
          selectedIndex: shell.currentIndex,
          onDestinationSelected: (index) => shell.goBranch(
            index,
            initialLocation: index == shell.currentIndex,
          ),
          destinations: const [
            NavigationDestination(
              icon: Icon(Icons.play_circle_outline),
              selectedIcon: Icon(Icons.play_circle),
              label: '播放器',
            ),
            NavigationDestination(
              icon: Icon(Icons.mic_none),
              selectedIcon: Icon(Icons.mic),
              label: '录音机',
            ),
          ],
        ),
      );
    }

    return Scaffold(
      body: Row(
        children: [
          NavigationRail(
            selectedIndex: shell.currentIndex,
            labelType: NavigationRailLabelType.all,
            onDestinationSelected: (index) => shell.goBranch(
              index,
              initialLocation: index == shell.currentIndex,
            ),
            destinations: const [
              NavigationRailDestination(
                icon: Icon(Icons.play_circle_outline),
                selectedIcon: Icon(Icons.play_circle),
                label: Text('播放器'),
              ),
              NavigationRailDestination(
                icon: Icon(Icons.mic_none),
                selectedIcon: Icon(Icons.mic),
                label: Text('录音机'),
              ),
            ],
          ),
          const VerticalDivider(width: 1),
          Expanded(child: child),
        ],
      ),
    );
  }
}
