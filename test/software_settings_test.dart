import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/app.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/app_controller.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/app_settings.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/transport.dart';

void main() {
  test(
    'AppSettingsService loads and saves settings through the native channel',
    () async {
      final calls = <MethodCall>[];
      const channel = MethodChannel('technology.rsodium/settings');
      final messenger =
          TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
      messenger.setMockMethodCallHandler(channel, (call) async {
        calls.add(call);
        if (call.method == 'getSettings') {
          return {
            'startMinimized': true,
            'closeDirect': false,
            'autoStart': true,
          };
        }
        if (call.method == 'setSetting') return true;
        return null;
      });
      addTearDown(() => messenger.setMockMethodCallHandler(channel, null));

      const service = AppSettingsService();
      final settings = await service.load();
      expect(settings.startMinimized, isTrue);
      expect(settings.closeDirect, isFalse);
      expect(settings.autoStart, isTrue);

      expect(await service.setSetting('closeDirect', true), isTrue);
      expect(calls.last.method, 'setSetting');
      expect(calls.last.arguments, {'key': 'closeDirect', 'value': true});
    },
  );

  testWidgets('Software settings page toggles persisted native settings', (
    tester,
  ) async {
    final calls = <MethodCall>[];
    const channel = MethodChannel('technology.rsodium/settings');
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call);
      if (call.method == 'getSettings') {
        return {
          'startMinimized': false,
          'closeDirect': false,
          'autoStart': false,
        };
      }
      if (call.method == 'setSetting') return true;
      return null;
    });
    addTearDown(() => messenger.setMockMethodCallHandler(channel, null));

    final transport = MockHidTransport()..present = false;
    final c = AppController(transport: transport);
    addTearDown(c.dispose);
    await c.scan();
    await tester.pumpWidget(TouchpadApp(controller: c));
    await tester.pumpAndSettle();

    await tester.tap(find.widgetWithText(ListTile, '软件设置'));
    await tester.pumpAndSettle();
    expect(find.text('启动与窗口行为'), findsOneWidget);
    expect(
      tester
          .widget<SwitchListTile>(
            find.widgetWithText(SwitchListTile, '启动时最小化到托盘'),
          )
          .value,
      isFalse,
    );

    await tester.tap(find.widgetWithText(SwitchListTile, '启动时最小化到托盘'));
    await tester.pumpAndSettle();
    expect(calls.where((call) => call.method == 'setSetting').last.arguments, {
      'key': 'startMinimized',
      'value': true,
    });
    expect(
      tester
          .widget<SwitchListTile>(
            find.widgetWithText(SwitchListTile, '启动时最小化到托盘'),
          )
          .value,
      isTrue,
    );

    await tester.tap(find.widgetWithText(SwitchListTile, '关闭窗口时直接退出软件'));
    await tester.pumpAndSettle();
    expect(calls.where((call) => call.method == 'setSetting').last.arguments, {
      'key': 'closeDirect',
      'value': true,
    });

    await tester.tap(find.widgetWithText(SwitchListTile, '开机自动启动'));
    await tester.pumpAndSettle();
    expect(calls.where((call) => call.method == 'setSetting').last.arguments, {
      'key': 'autoStart',
      'value': true,
    });
    expect(find.text('设置保存失败，请检查系统权限后重试。'), findsNothing);
    expect(tester.takeException(), isNull);
  });
}
