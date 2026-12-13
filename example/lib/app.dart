import 'package:material_ui/material_ui.dart';
import 'package:xue_hua_adaptive_sliding_layout/xue_hua_adaptive_sliding_layout.dart';

import 'router/app_router.dart';
import 'theme/app_theme.dart';

/// Root application widget using [AdaptiveRouter] and [AppTheme].
/// 使用 [AdaptiveRouter] 与 [AppTheme] 的示例应用根组件。
class ExampleApp extends StatefulWidget {
  /// Creates the example application. / 创建示例应用。
  const ExampleApp({super.key});

  @override
  State<ExampleApp> createState() => _ExampleAppState();
}

class _ExampleAppState extends State<ExampleApp> {
  late final AdaptiveRouter _router;

  @override
  void initState() {
    super.initState();
    _router = AppRouter.create();
  }

  @override
  void dispose() {
    _router.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return MaterialApp.router(
      title: 'xue_hua_audio',
      theme: AppTheme.light,
      darkTheme: AppTheme.dark,
      routerConfig: _router,
    );
  }
}
