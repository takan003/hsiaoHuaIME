#include "candidate_window.h"

#include "engine/utf8.h"
#include "text_service.h"

#include <windowsx.h>

#include <algorithm>

namespace wanyung {
namespace {

constexpr wchar_t kClassName[] = L"WanYungCandidateWindow";
constexpr int kRowHeight = 28;
constexpr int kWidth = 280;
constexpr int kPadding = 8;

ATOM RegisterCandidateClass() {
  static ATOM atom = 0;
  if (atom) return atom;
  WNDCLASSEXW wc {};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = CandidateWindow::WndProc;
  wc.hInstance = ModuleInstance();
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = kClassName;
  atom = RegisterClassExW(&wc);
  return atom;
}

}  // namespace

CandidateWindow::CandidateWindow(TextService* owner) : owner_(owner) {}

CandidateWindow::~CandidateWindow() {
  if (hwnd_) DestroyWindow(hwnd_);
}

void CandidateWindow::EnsureWindow() {
  if (hwnd_) return;
  RegisterCandidateClass();
  hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, kClassName, L"萬用注音",
                          WS_POPUP | WS_BORDER, 0, 0, kWidth, kRowHeight, nullptr, nullptr, ModuleInstance(), this);
}

namespace {

RECT WorkAreaFor(const RECT& anchor) {
  HMONITOR monitor = MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST);
  MONITORINFO info {};
  info.cbSize = sizeof(info);
  if (monitor && GetMonitorInfoW(monitor, &info)) return info.rcWork;
  RECT work {
      GetSystemMetrics(SM_XVIRTUALSCREEN),
      GetSystemMetrics(SM_YVIRTUALSCREEN),
      GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN),
      GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN),
  };
  return work;
}

POINT PlaceCandidateWindow(const RECT& anchor, int width, int height) {
  const RECT work = WorkAreaFor(anchor);
  constexpr int kMargin = 4;
  int x = anchor.left;
  int y = anchor.bottom + kMargin;
  if (x + width > work.right - kMargin) x = work.right - kMargin - width;
  if (x < work.left + kMargin) x = work.left + kMargin;
  if (y + height > work.bottom - kMargin) {
    const int above = anchor.top - kMargin - height;
    y = above >= work.top + kMargin ? above : work.bottom - kMargin - height;
  }
  if (y < work.top + kMargin) y = work.top + kMargin;
  if (y + height > work.bottom - kMargin) y = std::max(static_cast<int>(work.top), static_cast<int>(work.bottom) - height);
  return POINT{x, y};
}

}  // namespace

void CandidateWindow::Show(const ComposerState& state, const RECT& anchor) {
  EnsureWindow();
  state_ = state;
  modeOnly_ = false;
  const int rows = std::max(1, std::min(9, static_cast<int>(state.candidates.size())));
  const int header = state.targetText.empty() ? 0 : kRowHeight;
  const int height = kPadding * 2 + header + rows * kRowHeight;
  const POINT origin = PlaceCandidateWindow(anchor, kWidth, height);
  SetWindowPos(hwnd_, HWND_TOPMOST, origin.x, origin.y, kWidth, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
  InvalidateRect(hwnd_, nullptr, TRUE);
}

void CandidateWindow::ShowMode(const std::string& mode) {
  EnsureWindow();
  modeOnly_ = true;
  state_ = ComposerState{};
  state_.mode = mode;
  POINT point {};
  GetCursorPos(&point);
  SetWindowPos(hwnd_, HWND_TOPMOST, point.x, point.y + 16, 88, 36, SWP_NOACTIVATE | SWP_SHOWWINDOW);
  InvalidateRect(hwnd_, nullptr, TRUE);
  SetTimer(hwnd_, 1, 700, nullptr);
}

void CandidateWindow::Hide() {
  if (modeOnly_) return;
  if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
}

void CandidateWindow::Paint(HDC hdc) {
  RECT client {};
  GetClientRect(hwnd_, &client);
  FillRect(hdc, &client, reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));
  SetBkMode(hdc, TRANSPARENT);
  HFONT font = CreateFontW(20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft JhengHei UI");
  HFONT old = static_cast<HFONT>(SelectObject(hdc, font));

  if (modeOnly_) {
    const wchar_t* label = state_.mode == "en" ? L"英文" : L"中文";
    DrawTextW(hdc, label, -1, &client, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  } else {
    const int header = state_.targetText.empty() ? 0 : kRowHeight;
    if (header) {
      RECT title {kPadding, kPadding, client.right - kPadding, kPadding + kRowHeight};
      const std::wstring label = L"正在選：" + Utf8ToWide(state_.targetText);
      DrawTextW(hdc, label.c_str(), -1, &title, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    const int count = std::min(9, static_cast<int>(state_.candidates.size()));
    for (int i = 0; i < count; ++i) {
      RECT row {kPadding, kPadding + header + i * kRowHeight, client.right - kPadding, kPadding + header + (i + 1) * kRowHeight};
      if (i == state_.candidateIndex) {
        HBRUSH brush = CreateSolidBrush(RGB(232, 240, 254));
        FillRect(hdc, &row, brush);
        DeleteObject(brush);
      }
      const std::wstring line = std::to_wstring(i + 1) + L"  " + Utf8ToWide(state_.candidates[static_cast<size_t>(i)].text);
      DrawTextW(hdc, line.c_str(), -1, &row, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
  }

  SelectObject(hdc, old);
  DeleteObject(font);
}

void CandidateWindow::OnClick(int x, int y) {
  if (modeOnly_) return;
  const int header = state_.targetText.empty() ? 0 : kRowHeight;
  const int index = (y - kPadding - header) / kRowHeight;
  if (index >= 0 && index < std::min(9, static_cast<int>(state_.candidates.size()))) {
    owner_->ChooseCandidate(index);
  }
  (void)x;
}

LRESULT CALLBACK CandidateWindow::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  CandidateWindow* self = nullptr;
  if (message == WM_NCCREATE) {
    auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
    self = static_cast<CandidateWindow*>(create->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->hwnd_ = hwnd;
  } else {
    self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);

  switch (message) {
    case WM_PAINT: {
      PAINTSTRUCT paint {};
      HDC hdc = BeginPaint(hwnd, &paint);
      self->Paint(hdc);
      EndPaint(hwnd, &paint);
      return 0;
    }
    case WM_LBUTTONDOWN:
      self->OnClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_TIMER:
      KillTimer(hwnd, 1);
      if (self->modeOnly_) {
        self->modeOnly_ = false;
        ShowWindow(hwnd, SW_HIDE);
      }
      return 0;
    case WM_MOUSEACTIVATE:
      return MA_NOACTIVATE;
    default:
      return DefWindowProcW(hwnd, message, wParam, lParam);
  }
}

}  // namespace wanyung
