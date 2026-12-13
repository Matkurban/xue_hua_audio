// UI driver test for the example app. Run with either:
//   flutter test integration_test/ui_driver_test.dart -d windows|linux|macos
//   flutter drive --driver=test_driver/integration_test.dart \
//       --target=integration_test/ui_driver_test.dart -d windows|linux|macos
//
// Note: AudioWaveform schedules a repeating ticker, so this test never uses
// pumpAndSettle (it would hang). Prefer fixed pumps instead.
import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:signal_wire/signal_wire.dart';
import 'package:xue_hua_audio/xue_hua_audio.dart';
import 'package:xue_hua_audio_example/di/audio_demo_module.dart';
import 'package:xue_hua_audio_example/main.dart';

Finder keyOf(String name) => find.byKey(ValueKey<String>(name));

Future<void> _pumpFor(WidgetTester tester, Duration total) async {
  final end = DateTime.now().add(total);
  while (DateTime.now().isBefore(end)) {
    await tester.pump(const Duration(milliseconds: 100));
  }
}

Future<bool> _waitForText(
  WidgetTester tester,
  String text, {
  Duration timeout = const Duration(seconds: 8),
}) async {
  final end = DateTime.now().add(timeout);
  while (DateTime.now().isBefore(end)) {
    await tester.pump(const Duration(milliseconds: 200));
    if (find.text(text).evaluate().isNotEmpty) return true;
  }
  return false;
}

Future<bool> _waitForKey(
  WidgetTester tester,
  String name, {
  Duration timeout = const Duration(seconds: 8),
}) async {
  final end = DateTime.now().add(timeout);
  while (DateTime.now().isBefore(end)) {
    await tester.pump(const Duration(milliseconds: 200));
    if (keyOf(name).evaluate().isNotEmpty) return true;
  }
  return false;
}

void main() {
  final binding = IntegrationTestWidgetsFlutterBinding.ensureInitialized();

  testWidgets('example UI: asset play, pause, stop, record, waveform styles', (
    tester,
  ) async {
    await tester.binding.setSurfaceSize(const Size(1200, 1000));
    addTearDown(() => tester.binding.setSurfaceSize(null));

    Wire.reset();
    Wire.installAll([AudioDemoModule()]);
    addTearDown(Wire.reset);

    // Prime microphone permission before the example UI touches it.
    final primer = AudioRecorder();
    try {
      final ok = await primer.hasPermission();
      expect(
        ok,
        isTrue,
        reason: 'microphone permission not granted for UI test',
      );
    } finally {
      await primer.dispose();
    }

    await tester.pumpWidget(const ExampleApp());
    await _pumpFor(tester, const Duration(milliseconds: 800));

    expect(find.text('播放器 Player'), findsOneWidget);
    expect(find.textContaining('Output device'), findsOneWidget);

    // Switch to Recorder tab first so the mic session is claimed before
    // AVPlayer playback.
    await tester.tap(find.text('录音机'));
    await _pumpFor(tester, const Duration(milliseconds: 500));

    expect(find.text('录音机 Recorder'), findsOneWidget);
    expect(keyOf('live-waveform'), findsOneWidget);
    expect(find.textContaining('Input device'), findsOneWidget);

    await tester.ensureVisible(keyOf('rec-start'));
    await tester.tap(keyOf('rec-start'));
    var enteredRecording = await _waitForText(
      tester,
      'recording',
      timeout: const Duration(seconds: 15),
    );
    if (!enteredRecording) {
      await tester.tap(keyOf('rec-start'));
      enteredRecording = await _waitForText(
        tester,
        'recording',
        timeout: const Duration(seconds: 15),
      );
    }
    expect(
      enteredRecording,
      isTrue,
      reason: 'recorder did not enter recording',
    );

    await tester.tap(find.text('Line'));
    await _pumpFor(tester, const Duration(milliseconds: 300));
    await tester.tap(find.text('Filled'));
    await _pumpFor(tester, const Duration(milliseconds: 300));
    await tester.tap(find.text('Bars'));
    await _pumpFor(tester, const Duration(milliseconds: 300));

    // Cycle through all 17 recording visualizer presets & gallery view.
    for (final type in RecordingVisualizerType.values) {
      final visKey = 'vis-${type.name}';
      await tester.ensureVisible(keyOf(visKey));
      await tester.tap(keyOf(visKey));
      await _pumpFor(tester, const Duration(milliseconds: 100));
    }
    await tester.ensureVisible(keyOf('vis-waveform'));
    await tester.tap(keyOf('vis-waveform'));
    await _pumpFor(tester, const Duration(milliseconds: 150));
    await tester.ensureVisible(keyOf('toggle-visualizer-gallery'));
    await tester.tap(keyOf('toggle-visualizer-gallery'));
    await _pumpFor(tester, const Duration(milliseconds: 300));
    expect(keyOf('visualizer-gallery-grid'), findsOneWidget);

    try {
      final bytes = await binding.takeScreenshot('ui_recording_bars');
      expect(bytes, isNotEmpty);
    } catch (_) {
      // Screenshots are optional on some embeds.
    }

    await tester.ensureVisible(keyOf('rec-pause-resume'));
    await tester.tap(keyOf('rec-pause-resume'));
    expect(
      await _waitForText(tester, 'paused'),
      isTrue,
      reason: 'recorder pause failed',
    );
    await tester.tap(keyOf('rec-pause-resume'));
    expect(
      await _waitForText(tester, 'recording'),
      isTrue,
      reason: 'recorder resume failed',
    );

    await tester.tap(keyOf('rec-stop'));
    expect(
      await _waitForKey(tester, 'rec-play'),
      isTrue,
      reason: 'play-recording button missing after stop',
    );

    await tester.tap(keyOf('rec-play'));
    await _pumpFor(tester, const Duration(milliseconds: 800));

    // Cancel path.
    await tester.ensureVisible(keyOf('rec-start'));
    await tester.tap(keyOf('rec-start'));
    expect(await _waitForText(tester, 'recording'), isTrue);
    await tester.tap(keyOf('rec-cancel'));
    await _pumpFor(tester, const Duration(milliseconds: 800));

    // Switch back to Player tab and test playback.
    await tester.tap(find.text('播放器'));
    await _pumpFor(tester, const Duration(milliseconds: 500));

    const assetKey = 'asset-assets/audio/message_ring.wav';
    await tester.ensureVisible(keyOf(assetKey));
    await tester.tap(keyOf(assetKey));
    await _pumpFor(tester, const Duration(milliseconds: 500));

    final leftIdle =
        await _waitForText(tester, 'playing') ||
        await _waitForText(
          tester,
          'completed',
          timeout: const Duration(seconds: 2),
        ) ||
        await _waitForText(
          tester,
          'paused',
          timeout: const Duration(seconds: 1),
        );
    expect(leftIdle, isTrue, reason: 'player never left idle after asset tap');

    if (find.text('playing').evaluate().isNotEmpty) {
      await tester.tap(keyOf('player-play-pause'));
      await _pumpFor(tester, const Duration(milliseconds: 500));
      expect(
        await _waitForText(tester, 'paused'),
        isTrue,
        reason: 'pause did not take effect',
      );
      await tester.tap(keyOf('player-play-pause'));
      await _pumpFor(tester, const Duration(milliseconds: 500));
    }

    await tester.tap(keyOf('player-stop'));
    await _pumpFor(tester, const Duration(milliseconds: 500));
  });
}
