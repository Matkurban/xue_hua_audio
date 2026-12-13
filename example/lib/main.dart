import 'package:flutter/widgets.dart';
import 'package:signal_wire/signal_wire.dart';

import 'app.dart';
import 'di/audio_demo_module.dart';

export 'app.dart' show ExampleApp;

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  Wire.installAll([AudioDemoModule()]);
  runApp(const ExampleApp());
}
