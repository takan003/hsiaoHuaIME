#include "ime_ui.h"

#include "text_service.h"

#include <string>
#include <vector>

namespace wanyung {
namespace {

bool FileExists(const std::wstring& path) {
  const DWORD attrs = GetFileAttributesW(path.c_str());
  return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring ModuleDirectory() {
  wchar_t path[MAX_PATH] = {};
  GetModuleFileNameW(ModuleInstance(), path, MAX_PATH);
  std::wstring full(path);
  const size_t slash = full.find_last_of(L"\\/");
  return slash == std::wstring::npos ? L"." : full.substr(0, slash);
}

std::wstring FindUiRoot() {
  const std::wstring moduleDir = ModuleDirectory();
  const std::wstring candidates[] = {
      L"C:\\Program Files\\wanYung\\ui",
      moduleDir + L"\\ui",
      moduleDir + L"\\..\\ui",
  };
  for (const std::wstring& root : candidates) {
    if (FileExists(root + L"\\runtime\\electron.exe") && FileExists(root + L"\\app\\main.cjs")) return root;
  }
  return {};
}

void LaunchUi(const wchar_t* page) {
  const std::wstring root = FindUiRoot();
  if (root.empty()) {
    MessageBoxW(nullptr, L"找不到小花輸入法介面。", L"小花輸入法", MB_OK | MB_ICONWARNING);
    return;
  }
  const std::wstring exe = root + L"\\runtime\\electron.exe";
  const std::wstring app = root + L"\\app";
  std::wstring command = L"\"" + exe + L"\" \"" + app + L"\" --page=" + page;
  std::vector<wchar_t> buffer(command.begin(), command.end());
  buffer.push_back(L'\0');
  STARTUPINFOW startup {};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process {};
  if (!CreateProcessW(exe.c_str(), buffer.data(), nullptr, nullptr, FALSE, 0, nullptr, root.c_str(), &startup, &process)) {
    MessageBoxW(nullptr, L"無法開啟小花輸入法介面。", L"小花輸入法", MB_OK | MB_ICONWARNING);
    return;
  }
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
}

}  // namespace

void ShowAboutWindow() { LaunchUi(L"about"); }

void ShowSettingsWindow() { LaunchUi(L"settings"); }

void HandleInputModeMenuCommand(UINT id) {
  if (id == kMenuSettings) ShowSettingsWindow();
  if (id == kMenuAbout) ShowAboutWindow();
}

void ShowInputModeMenu(POINT pt) {
  if (pt.x == 0 && pt.y == 0) GetCursorPos(&pt);
  HWND host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"STATIC", L"WanYungMenuHost", WS_POPUP, pt.x, pt.y, 1, 1,
                              nullptr, nullptr, ModuleInstance(), nullptr);
  if (!host) return;
  HMENU menu = CreatePopupMenu();
  if (!menu) {
    DestroyWindow(host);
    return;
  }
  AppendMenuW(menu, MF_STRING, kMenuSettings, L"設定");
  AppendMenuW(menu, MF_STRING, kMenuAbout, L"說明");
  ShowWindow(host, SW_SHOW);
  SetForegroundWindow(host);
  const UINT command =
      TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, host, nullptr);
  PostMessageW(host, WM_NULL, 0, 0);
  DestroyMenu(menu);
  DestroyWindow(host);
  if (command) HandleInputModeMenuCommand(command);
}

}  // namespace wanyung
