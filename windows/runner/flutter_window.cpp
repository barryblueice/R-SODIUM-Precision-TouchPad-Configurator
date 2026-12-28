#include "flutter_window.h"

#include <flutter/standard_method_codec.h>

#include <optional>
#include <string>

#include "flutter/generated_plugin_registrant.h"

namespace {
std::wstring Utf8ToWide(const std::string& value) {
  if (value.empty()) return {};
  const int size = MultiByteToWideChar(CP_UTF8, 0, value.data(),
                                       static_cast<int>(value.size()), nullptr, 0);
  if (size <= 0) return {};
  std::wstring result(static_cast<size_t>(size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, value.data(),
                      static_cast<int>(value.size()), result.data(), size);
  return result;
}

const flutter::EncodableValue* FindValue(const flutter::EncodableMap& map,
                                         const char* key) {
  const auto it = map.find(flutter::EncodableValue(key));
  return it == map.end() ? nullptr : &it->second;
}

bool BoolValue(const flutter::EncodableMap& map, const char* key,
               bool fallback) {
  const auto* value = FindValue(map, key);
  if (!value) return fallback;
  if (const auto* v = std::get_if<bool>(value)) return *v;
  return fallback;
}

int IntValue(const flutter::EncodableMap& map, const char* key, int fallback) {
  const auto* value = FindValue(map, key);
  if (!value) return fallback;
  if (const auto* v = std::get_if<int32_t>(value)) return *v;
  if (const auto* v = std::get_if<int64_t>(value)) return static_cast<int>(*v);
  return fallback;
}

std::string StringValue(const flutter::EncodableMap& map, const char* key,
                        const char* fallback) {
  const auto* value = FindValue(map, key);
  if (!value) return fallback;
  if (const auto* v = std::get_if<std::string>(value)) return *v;
  return fallback;
}
}  // namespace

FlutterWindow::FlutterWindow(const flutter::DartProject& project)
    : project_(project) {}

FlutterWindow::~FlutterWindow() {}

bool FlutterWindow::OnCreate() {
  if (!Win32Window::OnCreate()) {
    return false;
  }

  RECT frame = GetClientArea();

  // The size here must match the window dimensions to avoid unnecessary surface
  // creation / destruction in the startup path.
  flutter_controller_ = std::make_unique<flutter::FlutterViewController>(
      frame.right - frame.left, frame.bottom - frame.top, project_);
  // Ensure that basic setup of the controller was successful.
  if (!flutter_controller_->engine() || !flutter_controller_->view()) {
    return false;
  }
  RegisterPlugins(flutter_controller_->engine());
  hid_bridge_ = std::make_unique<HidBridge>(
      flutter_controller_->engine()->messenger(), GetHandle());
  tray_ = std::make_unique<TrayIcon>(GetHandle(), GetModuleHandleW(nullptr),
                                     [this]() {
                                       exiting_ = true;
                                       if (HWND window = GetHandle()) {
                                         PostMessageW(window, WM_CLOSE, 0, 0);
                                       }
                                     });
  tray_->Create();
  tray_channel_ =
      std::make_unique<flutter::MethodChannel<flutter::EncodableValue>>(
          flutter_controller_->engine()->messenger(),
          "technology.rsodium/tray", &flutter::StandardMethodCodec::GetInstance());
  tray_channel_->SetMethodCallHandler(
      [this](const auto& call,
             std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>>
                 result) {
        if (call.method_name() != "update") {
          result->NotImplemented();
          return;
        }
        const auto* map =
            std::get_if<flutter::EncodableMap>(call.arguments());
        if (!map) {
          result->Error("argument", "Expected map");
          return;
        }
        const bool connected = BoolValue(*map, "connected", false);
        const bool wireless = BoolValue(*map, "wireless", false);
        const std::string code = StringValue(*map, "connection", "none");
        const std::wstring connection = code == "2.4g" ? L"2.4G 无线"
                                          : code == "usb" ? L"USB 有线"
                                                          : L"未连接";
        const std::string device = StringValue(*map, "device", "");
        const int battery = IntValue(*map, "battery", -1);
        if (tray_) {
          tray_->Update(connected, wireless, connection, Utf8ToWide(device),
                        battery);
        }
        result->Success();
      });
  SetChildContent(flutter_controller_->view()->GetNativeWindow());

  flutter_controller_->engine()->SetNextFrameCallback([&]() {
    this->Show();
  });

  // Flutter can complete the first frame before the "show window" callback is
  // registered. The following call ensures a frame is pending to ensure the
  // window is shown. It is a no-op if the first frame hasn't completed yet.
  flutter_controller_->ForceRedraw();

  return true;
}

void FlutterWindow::OnDestroy() {
  if (tray_channel_) {
    tray_channel_->SetMethodCallHandler(nullptr);
    tray_channel_.reset();
  }
  if (tray_) {
    tray_->Destroy();
    tray_.reset();
  }
  hid_bridge_.reset();
  if (flutter_controller_) {
    flutter_controller_ = nullptr;
  }

  Win32Window::OnDestroy();
}

LRESULT
FlutterWindow::MessageHandler(HWND hwnd, UINT const message,
                              WPARAM const wparam,
                              LPARAM const lparam) noexcept {
  if (message == HidBridge::kCompleteMessage && hid_bridge_) {
    hid_bridge_->DrainCompletions();
    return 0;
  }
  if (tray_) {
    LRESULT tray_result = 0;
    if (tray_->HandleMessage(message, wparam, lparam, &tray_result)) {
      return tray_result;
    }
  }
  if (message == WM_CLOSE) {
    if (!exiting_) {
      ShowWindow(hwnd, SW_HIDE);
      return 0;
    }
    DestroyWindow(hwnd);
    return 0;
  }
  if (message == WM_GETMINMAXINFO) {
    auto* limits = reinterpret_cast<MINMAXINFO*>(lparam);
    const UINT dpi = GetDpiForWindow(hwnd);
    limits->ptMinTrackSize.x = MulDiv(800, dpi, 96);
    limits->ptMinTrackSize.y = MulDiv(640, dpi, 96);
    return 0;
  }
  // Give Flutter, including plugins, an opportunity to handle window messages.
  if (flutter_controller_) {
    std::optional<LRESULT> result =
        flutter_controller_->HandleTopLevelWindowProc(hwnd, message, wparam,
                                                      lparam);
    if (result) {
      return *result;
    }
  }

  switch (message) {
    case WM_FONTCHANGE:
      flutter_controller_->engine()->ReloadSystemFonts();
      break;
  }

  return Win32Window::MessageHandler(hwnd, message, wparam, lparam);
}
