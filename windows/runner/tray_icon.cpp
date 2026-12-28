#include "tray_icon.h"

#include <cwchar>
#include <utility>

#include "resource.h"
#include "tray_logic.h"

namespace {
constexpr UINT kIconId = 1;
constexpr UINT kMenuOpen = 1;
constexpr UINT kMenuExit = 2;

std::wstring TooltipText(bool connected, bool wireless,
                         const std::wstring& connection,
                         const std::wstring& device, int battery) {
  std::wstring text = device.empty() ? L"R-SODIUM 配置器" : device + L"\nR-SODIUM 配置器";
  text += connected ? L"\n状态：已连接" : L"\n状态：未连接";
  text += connected ? L"\n连接方式：" + connection : L"\n连接方式：—";
  if (connected && wireless) {
    text += battery >= 0 ? L"\n电量：" + std::to_wstring(battery) + L"%" : L"\n电量：未知";
  }
  return text;
}

NOTIFYICONDATAW IconData(HWND window) {
  NOTIFYICONDATAW data{};
  data.cbSize = sizeof(data);
  data.hWnd = window;
  data.uID = kIconId;
  return data;
}
}  // namespace

TrayIcon::TrayIcon(HWND window, HINSTANCE instance,
                   std::function<void()> on_exit)
    : window_(window), instance_(instance), on_exit_(std::move(on_exit)) {}

TrayIcon::~TrayIcon() { Destroy(); }

bool TrayIcon::Create() {
  icon_ = LoadIconW(instance_ ? instance_ : GetModuleHandleW(nullptr),
                    MAKEINTRESOURCEW(IDI_APP_ICON));
  if (!icon_) icon_ = LoadIconW(nullptr, IDI_APPLICATION);
  taskbar_created_message_ = RegisterWindowMessageW(L"TaskbarCreated");
  AddIcon();
  return icon_added_;
}

void TrayIcon::Destroy() {
  RemoveIcon();
  icon_ = nullptr;
}

void TrayIcon::AddIcon() {
  if (!window_ || !IsWindow(window_)) return;
  NOTIFYICONDATAW data = IconData(window_);
  data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  data.uCallbackMessage = kCallbackMessage;
  data.hIcon = icon_;
  const std::wstring tip = TooltipText(connected_, wireless_, connection_,
                                       device_, battery_);
  wcsncpy_s(data.szTip, _countof(data.szTip), tip.c_str(), _TRUNCATE);
  icon_added_ = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
}

void TrayIcon::RemoveIcon() {
  if (!icon_added_ || !window_) {
    icon_added_ = false;
    return;
  }
  NOTIFYICONDATAW data = IconData(window_);
  Shell_NotifyIconW(NIM_DELETE, &data);
  icon_added_ = false;
}

void TrayIcon::RefreshTooltip() {
  if (!window_ || !IsWindow(window_)) return;
  if (!icon_added_) {
    AddIcon();
    return;
  }
  NOTIFYICONDATAW data = IconData(window_);
  data.uFlags = NIF_TIP;
  const std::wstring tip = TooltipText(connected_, wireless_, connection_,
                                       device_, battery_);
  wcsncpy_s(data.szTip, _countof(data.szTip), tip.c_str(), _TRUNCATE);
  if (!Shell_NotifyIconW(NIM_MODIFY, &data)) AddIcon();
}

void TrayIcon::Update(bool connected, bool wireless,
                      const std::wstring& connection, const std::wstring& device,
                      int battery) {
  connected_ = connected;
  wireless_ = wireless;
  connection_ = connection;
  device_ = device;
  battery_ = battery;

  if (ResetLowBatteryNotification(connected_, wireless_, battery_)) {
    low_battery_notified_ = false;
  } else if (ShouldNotifyLowBattery(connected_, wireless_, battery_,
                                   low_battery_notified_)) {
    if (!icon_added_) AddIcon();
    NotifyLowBattery(battery_);
    low_battery_notified_ = true;
  }
  RefreshTooltip();
}

void TrayIcon::NotifyLowBattery(int battery) {
  if (!window_ || !IsWindow(window_)) return;
  NOTIFYICONDATAW data = IconData(window_);
  data.uFlags = NIF_INFO;
  wcsncpy_s(data.szInfoTitle, _countof(data.szInfoTitle),
            L"触摸板电量低", _TRUNCATE);
  const std::wstring text =
      L"设备电量仅剩 " + std::to_wstring(battery) + L"%，请及时充电。";
  wcsncpy_s(data.szInfo, _countof(data.szInfo), text.c_str(), _TRUNCATE);
  data.dwInfoFlags = NIIF_WARNING;
  Shell_NotifyIconW(NIM_MODIFY, &data);
}

void TrayIcon::ShowMainWindow() {
  if (!window_ || !IsWindow(window_)) return;
  if (IsIconic(window_)) {
    ShowWindow(window_, SW_RESTORE);
  } else {
    ShowWindow(window_, SW_SHOW);
  }
  SetForegroundWindow(window_);
}

void TrayIcon::ShowContextMenu() {
  HMENU menu = CreatePopupMenu();
  if (!menu) return;

  const std::wstring status =
      connected_ ? L"状态：已连接" : L"状态：未连接";
  AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, status.c_str());
  const std::wstring link =
      connected_ ? L"连接方式：" + connection_ : L"连接方式：—";
  AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, link.c_str());
  if (connected_ && wireless_) {
    const std::wstring battery = battery_ >= 0
                                     ? L"电量：" + std::to_wstring(battery_) + L"%"
                                     : L"电量：未知";
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, battery.c_str());
  }
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kMenuOpen, L"打开主窗口");
  AppendMenuW(menu, MF_STRING, kMenuExit, L"退出");
  SetMenuDefaultItem(menu, kMenuOpen, FALSE);

  POINT cursor{};
  GetCursorPos(&cursor);
  SetForegroundWindow(window_);
  const UINT command = static_cast<UINT>(TrackPopupMenu(
      menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, cursor.x,
      cursor.y, 0, window_, nullptr));
  DestroyMenu(menu);
  if (command == kMenuOpen) {
    ShowMainWindow();
  } else if (command == kMenuExit && on_exit_) {
    on_exit_();
  }
  PostMessageW(window_, WM_NULL, 0, 0);
}

bool TrayIcon::HandleMessage(UINT message, WPARAM wparam, LPARAM lparam,
                             LRESULT* result) {
  if (taskbar_created_message_ != 0 && message == taskbar_created_message_) {
    icon_added_ = false;
    AddIcon();
    if (result) *result = 0;
    return true;
  }
  if (message != kCallbackMessage) return false;
  if (static_cast<UINT>(wparam) == kIconId) {
    switch (static_cast<UINT>(lparam)) {
      case WM_LBUTTONDBLCLK:
        ShowMainWindow();
        break;
      case WM_RBUTTONUP:
      case WM_CONTEXTMENU:
        ShowContextMenu();
        break;
      default:
        break;
    }
  }
  if (result) *result = 0;
  return true;
}
