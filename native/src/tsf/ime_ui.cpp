#include "ime_ui.h"

#include "guids.h"
#include "text_service.h"

#include <algorithm>
#include <string>
#include <vector>

namespace HsiaoHua {
namespace {

class FsRedirectionOff {
 public:
  FsRedirectionOff() {
    BOOL wow64 = FALSE;
    if (IsWow64Process(GetCurrentProcess(), &wow64) && wow64) {
      disabled_ = Wow64DisableWow64FsRedirection(&cookie_);
    }
  }

  ~FsRedirectionOff() {
    if (disabled_) Wow64RevertWow64FsRedirection(cookie_);
  }

  FsRedirectionOff(const FsRedirectionOff&) = delete;
  FsRedirectionOff& operator=(const FsRedirectionOff&) = delete;

 private:
  PVOID cookie_ = nullptr;
  BOOL disabled_ = FALSE;
};

bool FileExists(const std::wstring& path) {
  const DWORD attrs = GetFileAttributesW(path.c_str());
  return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring EnvVar(const wchar_t* name) {
  wchar_t buffer[32768] = {};
  const DWORD length = GetEnvironmentVariableW(name, buffer, static_cast<DWORD>(std::size(buffer)));
  if (length == 0 || length >= std::size(buffer)) return {};
  return buffer;
}

std::wstring ModulePath() {
  wchar_t path[32768] = {};
  const DWORD length = GetModuleFileNameW(ModuleInstance(), path, static_cast<DWORD>(std::size(path)));
  if (length == 0 || length >= std::size(path)) return {};
  return path;
}

std::wstring DirectoryOf(const std::wstring& path) {
  const size_t slash = path.find_last_of(L"\\/");
  return slash == std::wstring::npos ? L"." : path.substr(0, slash);
}

void AddUnique(std::vector<std::wstring>& items, const std::wstring& value) {
  if (value.empty()) return;
  for (const std::wstring& item : items) {
    if (_wcsicmp(item.c_str(), value.c_str()) == 0) return;
  }
  items.push_back(value);
}

void AddUiBesideDll(std::vector<std::wstring>& roots, const std::wstring& dllPath) {
  if (dllPath.empty()) return;
  const std::wstring dir = DirectoryOf(dllPath);
  AddUnique(roots, dir + L"\\ui");
  AddUnique(roots, dir + L"\\..\\ui");
}

void AddRegisteredDll(std::vector<std::wstring>& dlls, DWORD view) {
  wchar_t clsid[64] = {};
  if (StringFromGUID2(CLSID_HsiaoHuaTextService, clsid, 64) <= 0) return;
  const std::wstring key = std::wstring(L"SOFTWARE\\Classes\\CLSID\\") + clsid + L"\\InprocServer32";
  wchar_t value[32768] = {};
  DWORD bytes = sizeof(value);
  if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), nullptr, RRF_RT_REG_SZ | view, nullptr, value, &bytes) ==
      ERROR_SUCCESS) {
    AddUnique(dlls, value);
  }
}

void AddProgramUi(std::vector<std::wstring>& roots, const wchar_t* envName, const wchar_t* folder) {
  const std::wstring base = EnvVar(envName);
  if (!base.empty()) AddUnique(roots, base + L"\\" + folder + L"\\ui");
}

bool UiRootReady(const std::wstring& root) {
  if (root.empty() || !FileExists(root + L"\\app\\main.cjs")) return false;
  return FileExists(root + L"\\runtime\\HsiaoHuaIME.exe") || FileExists(root + L"\\runtime\\小花輸入法.exe") ||
         FileExists(root + L"\\runtime\\electron.exe");
}

std::wstring UiExecutable(const std::wstring& root) {
  const std::wstring ascii = root + L"\\runtime\\HsiaoHuaIME.exe";
  if (FileExists(ascii)) return ascii;
  const std::wstring branded = root + L"\\runtime\\小花輸入法.exe";
  if (FileExists(branded)) return branded;
  return root + L"\\runtime\\electron.exe";
}

std::wstring FindUiRoot() {
  std::vector<std::wstring> roots;
  std::vector<std::wstring> dlls;
  AddRegisteredDll(dlls, RRF_SUBKEY_WOW6464KEY);
  AddRegisteredDll(dlls, RRF_SUBKEY_WOW6432KEY);
  for (const std::wstring& dll : dlls) AddUiBesideDll(roots, dll);

  AddUiBesideDll(roots, ModulePath());
  AddProgramUi(roots, L"ProgramW6432", L"HsiaoHuaIME");
  AddProgramUi(roots, L"ProgramFiles", L"HsiaoHuaIME");
  AddProgramUi(roots, L"ProgramFiles(x86)", L"HsiaoHuaIME");
  AddUnique(roots, L"C:\\Program Files\\HsiaoHuaIME\\ui");
  AddProgramUi(roots, L"ProgramW6432", L"wanYung");
  AddProgramUi(roots, L"ProgramFiles", L"wanYung");
  AddUnique(roots, L"C:\\Program Files\\wanYung\\ui");

  for (const std::wstring& root : roots) {
    if (UiRootReady(root)) return root;
  }
  return {};
}

void LaunchUi(const wchar_t* page) {
  const FsRedirectionOff redirection;
  const std::wstring root = FindUiRoot();
  if (root.empty()) {
    MessageBoxW(nullptr, L"找不到小花輸入法介面。", L"小花輸入法", MB_OK | MB_ICONWARNING);
    return;
  }
  const std::wstring exe = UiExecutable(root);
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

constexpr wchar_t kModeToastClass[] = L"HsiaoHuaModeToast";
constexpr UINT_PTR kModeToastTimer = 1;
constexpr UINT kModeToastDurationMs = 900;
thread_local HWND g_modeToast = nullptr;
thread_local std::wstring g_modeToastText;

int ToastDpi() {
  HDC dc = GetDC(nullptr);
  const int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
  if (dc) ReleaseDC(nullptr, dc);
  return dpi > 0 ? dpi : 96;
}

LRESULT CALLBACK ModeToastProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  switch (message) {
    case WM_PAINT: {
      PAINTSTRUCT paint {};
      HDC hdc = BeginPaint(hwnd, &paint);
      RECT client {};
      GetClientRect(hwnd, &client);
      HBRUSH background = CreateSolidBrush(RGB(32, 32, 32));
      FillRect(hdc, &client, background);
      DeleteObject(background);
      SetBkMode(hdc, TRANSPARENT);
      SetTextColor(hdc, RGB(255, 255, 255));
      const int dpi = ToastDpi();
      HFONT font = CreateFontW(-MulDiv(22, dpi, 96), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, L"Microsoft JhengHei UI");
      HGDIOBJ previous = font ? SelectObject(hdc, font) : nullptr;
      DrawTextW(hdc, g_modeToastText.c_str(), -1, &client,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      if (previous) SelectObject(hdc, previous);
      if (font) DeleteObject(font);
      EndPaint(hwnd, &paint);
      return 0;
    }
    case WM_TIMER:
      if (wParam == kModeToastTimer) {
        KillTimer(hwnd, kModeToastTimer);
        ShowWindow(hwnd, SW_HIDE);
      }
      return 0;
    case WM_ERASEBKGND:
      return 1;
    default:
      return DefWindowProcW(hwnd, message, wParam, lParam);
  }
}

ATOM RegisterModeToastClass() {
  static ATOM atom = 0;
  if (atom) return atom;
  WNDCLASSEXW wc {};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = ModeToastProc;
  wc.hInstance = ModuleInstance();
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = kModeToastClass;
  atom = RegisterClassExW(&wc);
  return atom;
}

}  // namespace

void ShowAboutWindow() { LaunchUi(L"about"); }

void ShowSettingsWindow() { LaunchUi(L"settings"); }

void ShowModeToast(const std::wstring& text) {
  if (text.empty()) return;
  if (!g_modeToast) {
    RegisterModeToastClass();
    g_modeToast = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT,
        kModeToastClass, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, ModuleInstance(), nullptr);
    if (!g_modeToast) return;
    SetLayeredWindowAttributes(g_modeToast, 0, 238, LWA_ALPHA);
  }
  g_modeToastText = text;
  const int dpi = ToastDpi();
  const int width = MulDiv(96, dpi, 96);
  const int height = MulDiv(42, dpi, 96);
  POINT point {};
  GetCursorPos(&point);
  const HMONITOR monitor = MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST);
  MONITORINFO info {};
  info.cbSize = sizeof(info);
  RECT work {};
  if (monitor && GetMonitorInfoW(monitor, &info)) {
    work = info.rcWork;
  } else {
    work = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  }
  const int margin = MulDiv(24, dpi, 96);
  const int x = work.right - width - margin;
  const int y = work.bottom - height - margin;
  const int radius = MulDiv(10, dpi, 96);
  HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, radius, radius);
  if (region && !SetWindowRgn(g_modeToast, region, TRUE)) DeleteObject(region);
  KillTimer(g_modeToast, kModeToastTimer);
  SetWindowPos(g_modeToast, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
  InvalidateRect(g_modeToast, nullptr, TRUE);
  SetTimer(g_modeToast, kModeToastTimer, kModeToastDurationMs, nullptr);
}

void HideModeToast() {
  if (!g_modeToast) return;
  KillTimer(g_modeToast, kModeToastTimer);
  DestroyWindow(g_modeToast);
  g_modeToast = nullptr;
}

void HandleInputModeMenuCommand(UINT id) {
  if (id == kMenuSettings) ShowSettingsWindow();
  if (id == kMenuAbout) ShowAboutWindow();
}

void ShowInputModeMenu(POINT pt) {
  if (pt.x == 0 && pt.y == 0) GetCursorPos(&pt);
  HWND host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"STATIC", L"HsiaoHuaMenuHost", WS_POPUP, pt.x, pt.y, 1, 1,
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

}  // namespace HsiaoHua
