import 'package:flutter/services.dart';

class SoftwareSettings {
  const SoftwareSettings({
    this.startMinimized = false,
    this.closeDirect = false,
    this.autoStart = false,
  });

  final bool startMinimized, closeDirect, autoStart;

  SoftwareSettings copyWith({
    bool? startMinimized,
    bool? closeDirect,
    bool? autoStart,
  }) => SoftwareSettings(
    startMinimized: startMinimized ?? this.startMinimized,
    closeDirect: closeDirect ?? this.closeDirect,
    autoStart: autoStart ?? this.autoStart,
  );
}

class AppSettingsService {
  const AppSettingsService({
    this.channel = const MethodChannel('technology.rsodium/settings'),
  });

  final MethodChannel channel;

  Future<SoftwareSettings> load() async {
    try {
      final values = await channel.invokeMethod<Map>('getSettings');
      bool read(String key) => values?[key] == true;
      return SoftwareSettings(
        startMinimized: read('startMinimized'),
        closeDirect: read('closeDirect'),
        autoStart: read('autoStart'),
      );
    } on MissingPluginException {
      return const SoftwareSettings();
    } on PlatformException {
      return const SoftwareSettings();
    }
  }

  Future<bool> setSetting(String key, bool value) async {
    try {
      return await channel.invokeMethod<bool>('setSetting', {
            'key': key,
            'value': value,
          }) ??
          false;
    } on MissingPluginException {
      return false;
    } on PlatformException {
      return false;
    }
  }
}
