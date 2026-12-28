import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/app.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/app_controller.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/config.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/device_client.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/protocol.dart';
import 'package:r_sodium_precision_touchpad_configurator/src/transport.dart';

class RecordingReceiverTransport extends MockHidTransport {
  RecordingReceiverTransport({super.receiver});
  final sequences = <int>[];
  final timeouts = <int>[];
  bool requireWirelessTimeout = false;
  bool dropInfo = false;
  int opens = 0;

  @override
  Future<void> open(String id) async {
    opens++;
    await super.open(id);
  }

  @override
  Future<void> send(Uint8List packet) async {
    final p = Packet.decode(packet);
    sequences.add(p.sequence);
    if (dropInfo && p.command == Command.info) return;
    await super.send(packet);
  }

  @override
  Future<Uint8List> read(int timeoutMs) async {
    timeouts.add(timeoutMs);
    if (requireWirelessTimeout && timeoutMs <= DeviceClient.wiredTimeoutMs) {
      throw const HidException('timeout', 'timeout shorter than 2.4G policy');
    }
    return super.read(timeoutMs);
  }
}

class RetryOnceTransport extends MockHidTransport {
  RetryOnceTransport() : super(receiver: true);
  final sequences = <int>[];
  int reads = 0;

  @override
  Future<void> send(Uint8List packet) async {
    sequences.add(Packet.decode(packet).sequence);
    await super.send(packet);
  }

  @override
  Future<Uint8List> read(int timeoutMs) async {
    if (reads++ == 0) {
      replies.clear();
      throw const HidException('timeout', 'test');
    }
    return super.read(timeoutMs);
  }
}

const receiverDevice = HidDevice(
  id: 'R',
  name: '2.4G Receiver',
  productId: 0x072D,
  dfuPath: 'receiver-path',
);
const touchpadDevice = HidDevice(
  id: 'T',
  name: 'Wired Touchpad',
  dfuPath: 'touchpad-path',
);

class DualTransport extends MockHidTransport {
  DualTransport({required this.attached});
  List<HidDevice> attached;
  final configs = <String, TouchpadConfig>{};
  final openedIds = <String>[];
  String? active;
  int featureGets = 0, batteryGets = 0;

  @override
  Future<List<HidDevice>> enumerate() async => attached;

  @override
  Future<void> open(String id) async {
    openedIds.add(id);
    await super.open(id);
    active = id;
    config = configs[id] ?? TouchpadConfig(intensity: id == 'R' ? 63 : 40);
  }

  @override
  Future<void> close() async {
    if (opened && active != null) configs[active!] = config;
    await super.close();
  }

  @override
  Future<int> getFeature(int reportId) async {
    if (active == 'R' && reportId == 0x44) {
      batteryGets++;
      return 88;
    }
    featureGets++;
    return super.getFeature(reportId);
  }
}

void main() {
  test(
    '2.4G receiver connects over RSTP with the wireless timeout profile',
    () async {
      final t = RecordingReceiverTransport(receiver: true)
        ..requireWirelessTimeout = true;
      final c = AppController(transport: t);
      addTearDown(c.dispose);
      await c.scan();
      expect(c.selected!.isReceiver, isTrue);
      expect(c.connected, isTrue, reason: c.error);
      expect(c.client.modern, isTrue);
      expect(c.client.wireless, isTrue);
      expect(c.current!.intensity, 63);
      expect(t.featureReads, 0);
      expect(t.featureWrites, 0);
      expect(t.batteryReads, 1);
      expect(c.batteryLevel, 85);
      expect(t.timeouts, isNotEmpty);
      expect(
        t.timeouts.every((ms) => ms > DeviceClient.wiredTimeoutMs),
        isTrue,
      );
    },
  );

  test('Wired touchpad keeps the 1500 ms timeout profile', () async {
    final t = RecordingReceiverTransport();
    final c = AppController(transport: t);
    addTearDown(c.dispose);
    await c.scan();
    expect(c.connected, isTrue, reason: c.error);
    expect(c.client.wireless, isFalse);
    expect(t.timeouts, isNotEmpty);
    expect(t.timeouts.every((ms) => ms <= DeviceClient.wiredTimeoutMs), isTrue);
  });

  test('2.4G retries keep the same sequence', () async {
    final t = RetryOnceTransport();
    final client = DeviceClient(t);
    addTearDown(client.close);
    final config = await client.connect('demo-receiver-v5', wireless: true);
    expect(config.intensity, 63);
    expect(client.modern, isTrue);
    expect(t.sequences, [1, 1, 2]);
    expect(t.reads, 3);
  });

  test(
    '2.4G handshake failure reports an error without Feature fallback',
    () async {
      final t = RecordingReceiverTransport(receiver: true)..dropInfo = true;
      final c = AppController(transport: t);
      addTearDown(c.dispose);
      await c.scan();
      expect(c.selected!.isReceiver, isTrue);
      expect(c.connected, isFalse);
      expect(c.error, contains('2.4G 接收器配置握手失败'));
      expect(t.featureReads, 0);
      expect(t.writes, 0);
    },
  );

  test('Direct receiver handshake failure is not treated as legacy', () async {
    final t = RecordingReceiverTransport(receiver: true)..dropInfo = true;
    final client = DeviceClient(t);
    addTearDown(client.close);
    await expectLater(
      client.connect('demo-receiver-v5', wireless: true),
      throwsA(
        isA<HidException>().having((e) => e.code, 'code', 'wireless_timeout'),
      ),
    );
    expect(client.modern, isFalse);
    expect(client.note, isEmpty);
    expect(t.featureReads, 0);
  });

  test(
    'Wired touchpad is preferred over receiver; receiver stays selectable',
    () async {
      final t = DualTransport(attached: [receiverDevice, touchpadDevice]);
      final c = AppController(transport: t);
      addTearDown(c.dispose);
      await c.scan();
      expect(c.selected!.id, touchpadDevice.id);
      expect(c.connected, isTrue, reason: c.error);
      expect(c.client.wireless, isFalse);
      expect(c.current!.intensity, 40);

      await c.connect(receiverDevice);
      expect(c.selected!.id, receiverDevice.id);
      expect(c.connected, isTrue, reason: c.error);
      expect(c.client.wireless, isTrue);
      expect(c.current!.intensity, 63);
      expect(t.featureGets, 0);
      expect(t.batteryGets, 1);
      expect(c.batteryLevel, 88);
      expect(c.isWirelessConnection, isTrue);
      expect(c.connectionCode, '2.4g');

      await c.connect(touchpadDevice);
      expect(c.selected!.id, touchpadDevice.id);
      expect(c.client.wireless, isFalse);
      expect(c.current!.intensity, 40);
      expect(c.batteryLevel, isNull);
      expect(c.isWirelessConnection, isFalse);
      expect(c.connectionCode, 'usb');
    },
  );

  test(
    '2.4G receiver battery reports valid values and clears unknown',
    () async {
      final t = RecordingReceiverTransport(receiver: true)..batteryLevel = 73;
      final c = AppController(transport: t);
      addTearDown(c.dispose);
      await c.scan();
      expect(c.batteryLevel, 73);
      expect(t.batteryReads, 1);
      expect(t.featureReads, 0);

      t.batteryLevel = 19;
      await c.pollBattery();
      expect(c.batteryLevel, 19);

      t.batteryLevel = 101;
      await c.pollBattery();
      expect(c.batteryLevel, isNull);

      t.batteryLevel = null;
      await c.pollBattery();
      expect(c.batteryLevel, isNull);
    },
  );

  test('Wired touchpad does not poll receiver battery', () async {
    final t = RecordingReceiverTransport()..batteryLevel = 73;
    final c = AppController(transport: t);
    addTearDown(c.dispose);
    await c.scan();
    expect(c.connected, isTrue, reason: c.error);
    expect(c.batteryLevel, isNull);
    expect(t.batteryReads, 0);
    expect(c.isWirelessConnection, isFalse);
    expect(c.connectionCode, 'usb');
  });

  testWidgets('Tray sync sends connection and battery updates', (tester) async {
    final calls = <MethodCall>[];
    const channel = MethodChannel('technology.rsodium/tray');
    final messenger =
        TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    messenger.setMockMethodCallHandler(channel, (call) async {
      calls.add(call);
      return null;
    });
    addTearDown(() => messenger.setMockMethodCallHandler(channel, null));

    final t = MockHidTransport(receiver: true)..batteryLevel = 85;
    final c = AppController(transport: t);
    addTearDown(c.dispose);
    await c.scan();
    await tester.pumpWidget(TouchpadApp(controller: c));
    await tester.pumpAndSettle();
    expect(calls, isNotEmpty);
    expect(calls.last.method, 'update');
    expect(calls.last.arguments, {
      'connected': true,
      'wireless': true,
      'connection': '2.4g',
      'battery': 85,
      'device': 'R-SODIUM 演示接收器',
    });

    t.batteryLevel = 18;
    await c.pollBattery();
    await tester.pumpAndSettle();
    expect((calls.last.arguments as Map)['battery'], 18);

    t.batteryLevel = null;
    await c.pollBattery();
    await tester.pumpAndSettle();
    expect((calls.last.arguments as Map)['battery'], -1);

    t.present = false;
    await c.scan();
    await tester.pumpAndSettle();
    expect((calls.last.arguments as Map)['connected'], false);
    expect((calls.last.arguments as Map)['wireless'], false);
    expect((calls.last.arguments as Map)['connection'], 'none');
  });

  test(
    '2.4G RSTP_RESTART waits for re-enumeration and verifies readback',
    () async {
      var now = DateTime.utc(2026, 1, 1);
      final t = RecordingReceiverTransport(receiver: true)
        ..writeStatus = Status.reconnect;
      final c = AppController(
        transport: t,
        now: () => now,
        wirelessReconnectDelay: const Duration(seconds: 3),
      );
      addTearDown(c.dispose);
      await c.scan();
      expect(c.connected, isTrue, reason: c.error);
      c.update(c.draft.copyWith(intensity: 70));
      await c.apply();
      expect(c.error, isNull);
      expect(c.connected, isFalse);
      expect(c.message, contains('重新枚举'));
      expect(c.current, isNull);

      final opensAfterApply = t.opens;
      await c.scan();
      expect(t.opens, opensAfterApply);

      now = now.add(const Duration(seconds: 3));
      await c.scan();
      expect(c.connected, isTrue, reason: c.error);
      expect(c.error, isNull);
      expect(c.message, contains('读回校验通过'));
      expect(c.current!.intensity, 70);
      expect(t.writes, 1);
      expect(t.opens, opensAfterApply + 1);
    },
  );

  test('2.4G reconnect rejects a mismatched readback', () async {
    var now = DateTime.utc(2026, 1, 1);
    final t = RecordingReceiverTransport(receiver: true)
      ..writeStatus = Status.reconnect
      ..ignoreWrites = true;
    final c = AppController(
      transport: t,
      now: () => now,
      wirelessReconnectDelay: const Duration(seconds: 3),
    );
    addTearDown(c.dispose);
    await c.scan();
    c.update(c.draft.copyWith(intensity: 70));
    await c.apply();
    expect(c.connected, isFalse);

    now = now.add(const Duration(seconds: 3));
    await c.scan();
    expect(c.connected, isTrue, reason: c.error);
    expect(c.error, contains('重连后读回不一致'));
    expect(c.current!.intensity, 63);
  });

  test('Receiver supports complete 52-byte RSTP write and readback', () async {
    final t = RecordingReceiverTransport(receiver: true)
      ..requireWirelessTimeout = true;
    final c = AppController(transport: t);
    addTearDown(c.dispose);
    await c.scan();
    final desired = c.draft.copyWith(
      intensity: 55,
      pressLevel: 3,
      light: 70,
      medium: 90,
      strong: 110,
      wirelessLight: 40,
      wirelessMedium: 60,
      wirelessStrong: 80,
      rotation: 1,
      sleepEnabled: true,
      sleepMs: 120000,
      autoSwitchConnection: false,
      customGestureHaptics: false,
      edges: [
        const EdgeConfig(
          enabled: true,
          action: EdgeAction.volume,
          width: 10,
          step: 2,
        ),
        ...c.draft.edges.skip(1),
      ],
      points: [
        const PointConfig(
          enabled: true,
          action: PointAction.copy,
          radius: 10,
          step: 2,
          allowPointToEdge: true,
        ),
        ...c.draft.points.skip(1),
      ],
    );
    c.update(desired);
    expect(c.canApply, isTrue);
    await c.apply();
    expect(c.error, isNull);
    expect(c.current!.same(desired), isTrue);
    expect(t.writes, 1);
    expect(t.featureReads, 0);
    expect(t.featureWrites, 0);
  });
}
