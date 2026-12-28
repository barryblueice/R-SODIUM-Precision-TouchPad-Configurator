#ifndef RUNNER_TRAY_ICON_H_
#define RUNNER_TRAY_ICON_H_

#include <windows.h>
#include <shellapi.h>

#include <functional>
#include <string>

class TrayIcon {
 public:
  static constexpr UINT kCallbackMessage = WM_APP + 73;

  TrayIcon(HWND window, HINSTANCE instance, std::function<void()> on_exit);
  ~TrayIcon();
  TrayIcon(const TrayIcon&) = delete;
  TrayIcon& operator=(const TrayIcon&) = delete;

  bool Create();
  void Destroy();
  void Update(bool connected, bool wireless, const std::wstring& connection,
              const std::wstring& device, int battery);
  bool HandleMessage(UINT message, WPARAM wparam, LPARAM lparam, LRESULT* result);

 private:
  void AddIcon();
  void RemoveIcon();
  void RefreshTooltip();
  void ShowMainWindow();
  void ShowContextMenu();
  void NotifyLowBattery(int battery);

  HWND window_;
  HINSTANCE instance_;
  std::function<void()> on_exit_;
  HICON icon_ = nullptr;
  UINT taskbar_created_message_ = 0;
  bool icon_added_ = false;
  bool connected_ = false;
  bool wireless_ = false;
  std::wstring connection_ = L"未连接";
  std::wstring device_;
  int battery_ = -1;
  bool low_battery_notified_ = false;
};
#endif  // RUNNER_TRAY_ICON_H_
