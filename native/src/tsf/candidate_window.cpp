#include "candidate_window.h"

#include "engine/utf8.h"
#include "text_service.h"

#include <windowsx.h>

#include <algorithm>
#include <string>

namespace HsiaoHua {
namespace {

constexpr wchar_t kClassName[] = L"HsiaoHuaCandidateWindow";
constexpr int kRowHeight = 28;
constexpr int kFooterHeight = 26;
constexpr int kMinWidth = 72;
constexpr int kPadding = 8;

int VisibleCandidateCount(const ComposerState& state) {
  const int size = static_cast<int>(state.candidates.size());
  if (size <= 0) return 1;
  const int pageStart = (state.candidateIndex / kCandidatePageSize) * kCandidatePageSize;
  return std::max(1, std::min(kCandidatePageSize, size - pageStart));
}

bool ShowsPager(const ComposerState& state) {
  return static_cast<int>(state.candidates.size()) > kCandidatePageSize;
}

bool IsEmojiScalar(uint32_t cp) {
  return (cp >= 0x1F000 && cp <= 0x1FAFF) || (cp >= 0x2600 && cp <= 0x27BF) || (cp >= 0x2300 && cp <= 0x23FF) ||
         cp == 0x200D || cp == 0xFE0F || cp == 0x20E3;
}

uint32_t NextScalar(const std::wstring& text, size_t& index) {
  uint32_t cp = text[index++];
  if (cp >= 0xD800 && cp <= 0xDBFF && index < text.size()) {
    const uint32_t low = text[index];
    if (low >= 0xDC00 && low <= 0xDFFF) {
      ++index;
      cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
    }
  }
  return cp;
}

void ApplyEmojiFont(IDWriteTextLayout* layout, const std::wstring& text) {
  size_t i = 0;
  while (i < text.size()) {
    const size_t start = i;
    const uint32_t cp = NextScalar(text, i);
    if (!IsEmojiScalar(cp) || cp == 0x200D || cp == 0xFE0F) continue;
    while (i < text.size()) {
      size_t look = i;
      const uint32_t next = NextScalar(text, look);
      if (!IsEmojiScalar(next)) break;
      i = look;
    }
    const DWRITE_TEXT_RANGE range {static_cast<UINT32>(start), static_cast<UINT32>(i - start)};
    layout->SetFontFamilyName(L"Segoe UI Emoji", range);
  }
}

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
  ReleaseText();
}

void CandidateWindow::EnsureWindow() {
  if (hwnd_) return;
  RegisterCandidateClass();
  hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, kClassName, L"小花輸入法",
                          WS_POPUP | WS_BORDER, 0, 0, kMinWidth, kRowHeight, nullptr, nullptr, ModuleInstance(), this);
}

bool CandidateWindow::EnsureText() {
  if (target_ && format_ && brush_) return true;
  if (!d2d_ && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d_))) return false;
  if (!write_ && FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                            reinterpret_cast<IUnknown**>(&write_)))) {
    return false;
  }
  if (!target_) {
    const D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
    if (FAILED(d2d_->CreateDCRenderTarget(&props, &target_))) return false;
  }
  if (!EnsureFont()) return false;
  if (format_) {
    format_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    format_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  }
  if (!brush_ && target_) {
    target_->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::Black), &brush_);
  }
  return target_ && format_ && brush_;
}

bool CandidateWindow::EnsureFont() {
  std::string name = "Microsoft JhengHei UI";
  if (Dictionary* dict = SharedDictionary()) {
    dict->ReloadUserData();
    if (!dict->Settings().inputFont.empty()) name = dict->Settings().inputFont;
  }
  const std::wstring face = Utf8ToWide(name);
  if (format_ && face_ == face) return true;
  if (format_) {
    format_->Release();
    format_ = nullptr;
  }
  if (!write_ ||
      FAILED(write_->CreateTextFormat(face.c_str(), nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, 18.0f, L"zh-TW", &format_))) {
    if (face == L"Microsoft JhengHei UI" || !write_ ||
        FAILED(write_->CreateTextFormat(L"Microsoft JhengHei UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                        DWRITE_FONT_STRETCH_NORMAL, 18.0f, L"zh-TW", &format_))) {
      return false;
    }
    face_ = L"Microsoft JhengHei UI";
    format_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    format_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    return true;
  }
  format_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  format_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  face_ = face;
  return true;
}

void CandidateWindow::ReleaseText() {
  if (brush_) brush_->Release();
  if (format_) format_->Release();
  face_.clear();
  if (target_) target_->Release();
  if (write_) write_->Release();
  if (d2d_) d2d_->Release();
  brush_ = nullptr;
  format_ = nullptr;
  target_ = nullptr;
  write_ = nullptr;
  d2d_ = nullptr;
}

IDWriteTextLayout* CandidateWindow::CreateLineLayout(const std::wstring& text, float width, float height) {
  if (!EnsureText() || text.empty()) return nullptr;
  IDWriteTextLayout* layout = nullptr;
  if (FAILED(write_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format_, width, height, &layout)) ||
      !layout) {
    return nullptr;
  }
  ApplyEmojiFont(layout, text);
  return layout;
}

float CandidateWindow::MeasureText(const std::wstring& text) {
  IDWriteTextLayout* layout = CreateLineLayout(text, 4096.0f, 40.0f);
  if (!layout) return 0;
  DWRITE_TEXT_METRICS metrics {};
  layout->GetMetrics(&metrics);
  layout->Release();
  return metrics.widthIncludingTrailingWhitespace;
}

int CandidateWindow::ContentWidth(int maxWidth) {
  float widest = 0;
  const int size = static_cast<int>(state_.candidates.size());
  const int pageStart = size == 0 ? 0 : (state_.candidateIndex / kCandidatePageSize) * kCandidatePageSize;
  const int count = VisibleCandidateCount(state_);
  for (int i = 0; i < count; ++i) {
    const int absolute = pageStart + i;
    if (absolute >= size) break;
    const std::wstring line =
        std::to_wstring(i + 1) + L"  " + Utf8ToWide(state_.candidates[static_cast<size_t>(absolute)].text);
    widest = std::max(widest, MeasureText(line));
  }
  if (ShowsPager(state_)) {
    const int pages = (size + kCandidatePageSize - 1) / kCandidatePageSize;
    const int page = state_.candidateIndex / kCandidatePageSize + 1;
    const std::wstring label = L"上一頁  " + std::to_wstring(page) + L"/" + std::to_wstring(pages) + L"  下一頁";
    widest = std::max(widest, MeasureText(label));
  }
  const int width = static_cast<int>(widest + 0.5f) + kPadding * 2 + 6;
  const int ceiling = std::max(kMinWidth, maxWidth);
  return std::max(kMinWidth, std::min(ceiling, width));
}

void CandidateWindow::DrawTextLine(const std::wstring& text, const RECT& row) {
  if (!target_ || !format_ || !brush_) return;
  const float width = static_cast<float>(std::max(1L, row.right - row.left));
  const float height = static_cast<float>(std::max(1L, row.bottom - row.top));
  IDWriteTextLayout* layout = CreateLineLayout(text, width, height);
  if (!layout) return;
  target_->DrawTextLayout(D2D1::Point2F(static_cast<float>(row.left), static_cast<float>(row.top)), layout, brush_,
                          D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT | D2D1_DRAW_TEXT_OPTIONS_CLIP);
  layout->Release();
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
  const int rows = VisibleCandidateCount(state);
  const int height = kPadding * 2 + rows * kRowHeight + (ShowsPager(state) ? kFooterHeight : 0);
  const RECT work = WorkAreaFor(anchor);
  const int maxWidth = std::max(kMinWidth, static_cast<int>(work.right - work.left) - 8);
  const int width = ContentWidth(maxWidth);
  const POINT origin = PlaceCandidateWindow(anchor, width, height);
  SetWindowPos(hwnd_, HWND_TOPMOST, origin.x, origin.y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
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

  if (!modeOnly_) {
    const int size = static_cast<int>(state_.candidates.size());
    const int pageStart = (state_.candidateIndex / kCandidatePageSize) * kCandidatePageSize;
    const int count = VisibleCandidateCount(state_);
    for (int i = 0; i < count; ++i) {
      const int absolute = pageStart + i;
      if (absolute >= size) break;
      if (absolute != state_.candidateIndex) continue;
      RECT row {kPadding, kPadding + i * kRowHeight, client.right - kPadding, kPadding + (i + 1) * kRowHeight};
      HBRUSH brush = CreateSolidBrush(RGB(232, 240, 254));
      FillRect(hdc, &row, brush);
      DeleteObject(brush);
    }
  }

  if (!EnsureText()) return;
  target_->BindDC(hdc, &client);
  target_->BeginDraw();
  if (modeOnly_) {
    const wchar_t* label = state_.mode == "en" ? L"英文" : L"中文";
    format_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    DrawTextLine(label, client);
    format_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
  } else {
    const int size = static_cast<int>(state_.candidates.size());
    const int pageStart = (state_.candidateIndex / kCandidatePageSize) * kCandidatePageSize;
    const int count = VisibleCandidateCount(state_);
    for (int i = 0; i < count; ++i) {
      const int absolute = pageStart + i;
      if (absolute >= size) break;
      RECT row {kPadding, kPadding + i * kRowHeight, client.right - kPadding, kPadding + (i + 1) * kRowHeight};
      const std::wstring line =
          std::to_wstring(i + 1) + L"  " + Utf8ToWide(state_.candidates[static_cast<size_t>(absolute)].text);
      DrawTextLine(line, row);
    }
    if (ShowsPager(state_)) {
      const int pages = (size + kCandidatePageSize - 1) / kCandidatePageSize;
      const int page = state_.candidateIndex / kCandidatePageSize + 1;
      RECT footer {kPadding, kPadding + count * kRowHeight, client.right - kPadding,
                   kPadding + count * kRowHeight + kFooterHeight};
      format_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
      const std::wstring label = L"上一頁  " + std::to_wstring(page) + L"/" + std::to_wstring(pages) + L"  下一頁";
      DrawTextLine(label, footer);
      format_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    }
  }
  target_->EndDraw();
}

void CandidateWindow::OnClick(int x, int y) {
  if (modeOnly_) return;
  const int count = VisibleCandidateCount(state_);
  const int rowsBottom = kPadding + count * kRowHeight;
  if (ShowsPager(state_) && y >= rowsBottom) {
    RECT client {};
    GetClientRect(hwnd_, &client);
    owner_->PageCandidates(x < client.right / 2 ? -1 : 1);
    return;
  }
  const int row = (y - kPadding) / kRowHeight;
  if (row < 0 || row >= count) return;
  const int pageStart = (state_.candidateIndex / kCandidatePageSize) * kCandidatePageSize;
  const int index = pageStart + row;
  if (index >= 0 && index < static_cast<int>(state_.candidates.size())) {
    owner_->ChooseCandidate(index);
  }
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

}  // namespace HsiaoHua
