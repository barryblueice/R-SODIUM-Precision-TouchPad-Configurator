#ifndef RUNNER_APP_SETTINGS_H_
#define RUNNER_APP_SETTINGS_H_

struct AppSettings {
  bool start_minimized = false;
  bool close_direct = false;
  bool auto_start = false;
};

AppSettings LoadAppSettings();
bool SaveStartMinimized(bool value);
bool SaveCloseDirect(bool value);
bool SaveAutoStart(bool value);
#endif  // RUNNER_APP_SETTINGS_H_
