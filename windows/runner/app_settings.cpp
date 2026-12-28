#include "app_settings.h"

#include <windows.h>

#include <string>
#include <vector>

namespace {
constexpr const wchar_t kSettingsKey[] =
    L"Software\\R-SODIUM\\PrecisionTouchPadConfigurator";
constexpr const wchar_t kRunKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t kRunValueName[] = L"RSodiumTouchpadConfigurator";

bool ReadDword(HKEY key, const wchar_t* name) {
  DWORD type = 0;
  DWORD value = 0;
  DWORD size = sizeof(value);
  return RegQueryValueExW(key, name, nullptr, &type,
                          reinterpret_cast<BYTE*>(&value),
                          &size) == ERROR_SUCCESS &&
         type == REG_DWORD && size == sizeof(value) && value != 0;
}

bool SaveDword(const wchar_t* name, bool value) {
  HKEY key = nullptr;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, nullptr, 0,
                      KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
    return false;
  }
  const DWORD data = value ? 1U : 0U;
  const LSTATUS status =
      RegSetValueExW(key, name, 0, REG_DWORD,
                     reinterpret_cast<const BYTE*>(&data),
                     static_cast<DWORD>(sizeof(data)));
  RegCloseKey(key);
  return status == ERROR_SUCCESS;
}

std::wstring ExecutablePath() {
  std::vector<wchar_t> buffer(1024);
  for (;;) {
    const DWORD length = GetModuleFileNameW(
        nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0) return {};
    if (length < buffer.size()) return std::wstring(buffer.data(), length);
    if (buffer.size() >= 32768) return {};
    buffer.resize(buffer.size() * 2);
  }
}

bool ReadAutoStart() {
  HKEY key = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_QUERY_VALUE, &key) !=
      ERROR_SUCCESS) {
    return false;
  }
  DWORD type = 0;
  DWORD size = 0;
  const LSTATUS status = RegQueryValueExW(key, kRunValueName, nullptr, &type,
                                          nullptr, &size);
  RegCloseKey(key);
  return status == ERROR_SUCCESS && type == REG_SZ &&
         size > sizeof(wchar_t);
}
}  // namespace

AppSettings LoadAppSettings() {
  AppSettings settings;
  HKEY key = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, KEY_QUERY_VALUE,
                    &key) == ERROR_SUCCESS) {
    settings.start_minimized = ReadDword(key, L"StartMinimized");
    settings.close_direct = ReadDword(key, L"CloseDirect");
    RegCloseKey(key);
  }
  settings.auto_start = ReadAutoStart();
  return settings;
}

bool SaveStartMinimized(bool value) {
  return SaveDword(L"StartMinimized", value);
}

bool SaveCloseDirect(bool value) { return SaveDword(L"CloseDirect", value); }

bool SaveAutoStart(bool value) {
  HKEY key = nullptr;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE,
                      nullptr, &key, nullptr) != ERROR_SUCCESS) {
    return false;
  }
  LSTATUS status = ERROR_SUCCESS;
  if (!value) {
    status = RegDeleteValueW(key, kRunValueName);
    if (status == ERROR_FILE_NOT_FOUND) status = ERROR_SUCCESS;
  } else {
    const std::wstring executable = ExecutablePath();
    if (executable.empty()) {
      RegCloseKey(key);
      return false;
    }
    const std::wstring command = L"\"" + executable + L"\"";
    status = RegSetValueExW(
        key, kRunValueName, 0, REG_SZ,
        reinterpret_cast<const BYTE*>(command.c_str()),
        static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
  }
  RegCloseKey(key);
  return status == ERROR_SUCCESS;
}
