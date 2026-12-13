import 'package:signal_wire/signal_wire.dart';

import '../controllers/audio_player_controller.dart';
import '../controllers/audio_recorder_controller.dart';

/// Dependency injection module registering shared audio demo controllers.
/// 注册示例应用共享音频控制器的依赖注入模块。
class AudioDemoModule extends WireModule {
  @override
  void register(WireContainer wire) {
    wire.lazyPut<AudioPlayerController>(
      AudioPlayerController.new,
      permanent: true,
    );
    wire.lazyPut<AudioRecorderController>(
      AudioRecorderController.new,
      permanent: true,
    );
  }
}
