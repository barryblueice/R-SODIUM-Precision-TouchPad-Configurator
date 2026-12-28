import 'package:flutter/services.dart';

class TrayService {
  const TrayService({
    this.channel = const MethodChannel('technology.rsodium/tray'),
  });

  final MethodChannel channel;

  Future<void> update({
    required bool connected,
    required bool wireless,
    required String connection,
    int? battery,
    String? device,
  }) async {
    try {
      await channel.invokeMethod<void>('update', {
        'connected': connected,
        'wireless': wireless,
        'connection': connection,
        'battery': battery ?? -1,
        'device': device ?? '',
      });
    } on MissingPluginException {
      // Non-Windows hosts and widget tests do not install the native tray.
    } on PlatformException {
      // Tray sync must never interrupt configuration.
    }
  }
}
