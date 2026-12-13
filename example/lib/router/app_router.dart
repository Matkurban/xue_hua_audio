import 'package:material_ui/material_ui.dart';
import 'package:xue_hua_adaptive_sliding_layout/xue_hua_adaptive_sliding_layout.dart';

import '../pages/player/player_controls_page.dart';
import '../pages/player/player_home_page.dart';
import '../pages/recorder/recorder_home_page.dart';
import '../pages/recorder/visualizer_gallery_page.dart';
import '../pages/widgets/pane_placeholder.dart';
import 'app_shell.dart';

/// Declarative [AdaptiveRouter] configuration for the example application.
/// 示例应用的声明式 [AdaptiveRouter] 路由配置。
abstract final class AppRouter {
  /// Route path for the playback source list. / 播放列表页路径。
  static const String playerHome = '/player';

  /// Route path for the playback controls detail pane. / 播放控制详情页路径。
  static const String playerControls = '/player/controls';

  /// Route path for the recorder home pane. / 录音首页路径。
  static const String recorderHome = '/recorder';

  /// Route path for the 16-visualizer gallery pane. / 16 款可视化画廊页路径。
  static const String recorderGallery = '/recorder/gallery';

  /// Creates the application [AdaptiveRouter]. / 创建应用路由实例。
  static AdaptiveRouter create() {
    return AdaptiveRouter(
      initialLocation: playerHome,
      routes: [
        AdaptiveShellRoute(
          builder: (context, shell, child) =>
              AppShell(shell: shell, child: child),
          branches: [
            AdaptiveBranch(
              placeholder: (_) => const PanePlaceholder(
                icon: Icons.headphones_outlined,
                title: '选择音频后查看播放控制面板',
                subtitle: '点击左侧内置音频、选择本地文件或输入网络 URL 即可开始播放',
              ),
              routes: [
                AdaptiveRoute(
                  path: playerHome,
                  title: (_) => '播放器',
                  builder: (context, state) => const PlayerHomePage(),
                  routes: [
                    AdaptiveRoute(
                      path: 'controls',
                      title: (_) => '播放控制',
                      builder: (context, state) => const PlayerControlsPage(),
                    ),
                  ],
                ),
              ],
            ),
            AdaptiveBranch(
              placeholder: (_) => const PanePlaceholder(
                icon: Icons.auto_awesome_outlined,
                title: '录音可视化全景画廊',
                subtitle: '点击“打开 16 款可视化画廊”即可在右侧同屏实时预览所有动效',
              ),
              routes: [
                AdaptiveRoute(
                  path: recorderHome,
                  title: (_) => '录音机',
                  builder: (context, state) => const RecorderHomePage(),
                  routes: [
                    AdaptiveRoute(
                      path: 'gallery',
                      title: (_) => '可视化画廊',
                      builder: (context, state) =>
                          const VisualizerGalleryPage(),
                    ),
                  ],
                ),
              ],
            ),
          ],
        ),
      ],
    );
  }
}
