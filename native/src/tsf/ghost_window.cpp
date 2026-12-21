#include "ghost_window.h"

#include "engine/utf8.h"
#include "text_service.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace wanyung {
namespace {

constexpr wchar_t kClassName[] = L"HsiaoHuaGhostWindow";
constexpr float kGhostAlpha = 0.42f;
constexpr UINT_PTR kRetryTimer = 1;
constexpr int kMaxRetries = 8;

ATOM RegisterGhostClass() {
  static ATOM atom = 0;
  if (atom) return atom;
  WNDCLASSEXW wc {};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = GhostWindow::WndProc;
  wc.hInstance = ModuleInstance();
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = kClassName;
  atom = RegisterClassExW(&wc);
  return atom;
}

int Luma(COLORREF color) {
  return (GetRValue(color) * 299 + GetGValue(color) * 587 + GetBValue(color) * 114) / 1000;
}

int LumaRgb(int r, int g, int b) {
  return (r * 299 + g * 587 + b * 114) / 1000;
}

bool FindInk(const uint8_t* bits, int width, int height, int stride, bool alphaMask, COLORREF background, RECT* ink) {
  const int bg = Luma(background);
  int minX = width;
  int minY = height;
  int maxX = -1;
  int maxY = -1;
  for (int y = 0; y < height; ++y) {
    const uint8_t* row = bits + y * stride;
    for (int x = 0; x < width; ++x) {
      const uint8_t* px = row + x * 4;
      bool hit = false;
      if (alphaMask) {
        hit = px[3] > 24;
      } else {
        hit = std::abs(LumaRgb(px[2], px[1], px[0]) - bg) >= 46;
      }
      if (!hit) continue;
      minX = std::min(minX, x);
      minY = std::min(minY, y);
      maxX = std::max(maxX, x);
      maxY = std::max(maxY, y);
    }
  }
  if (maxX < minX || maxY < minY) return false;

  // A composition underline is a thin full-width stroke under the glyphs.
  if (maxY > minY) {
    int bottomHits = 0;
    int aboveHits = 0;
    const uint8_t* bottom = bits + maxY * stride;
    const uint8_t* above = bits + (maxY - 1) * stride;
    for (int x = minX; x <= maxX; ++x) {
      const uint8_t* bpx = bottom + x * 4;
      const uint8_t* apx = above + x * 4;
      const bool bottomHit = alphaMask ? bpx[3] > 24 : std::abs(LumaRgb(bpx[2], bpx[1], bpx[0]) - bg) >= 46;
      const bool aboveHit = alphaMask ? apx[3] > 24 : std::abs(LumaRgb(apx[2], apx[1], apx[0]) - bg) >= 46;
      if (bottomHit) ++bottomHits;
      if (aboveHit) ++aboveHits;
    }
    const int span = maxX - minX + 1;
    if (bottomHits * 10 >= span * 7 && aboveHits * 2 < bottomHits) --maxY;
  }

  ink->left = minX;
  ink->top = minY;
  ink->right = maxX + 1;
  ink->bottom = maxY + 1;
  return ink->bottom - ink->top >= 6;
}

}  // namespace

GhostWindow::GhostWindow() = default;

GhostWindow::~GhostWindow() {
  if (hwnd_) {
    KillTimer(hwnd_, kRetryTimer);
    DestroyWindow(hwnd_);
  }
  ReleaseText();
}

LRESULT CALLBACK GhostWindow::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  GhostWindow* self = nullptr;
  if (message == WM_NCCREATE) {
    auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
    self = static_cast<GhostWindow*>(create->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
  } else {
    self = reinterpret_cast<GhostWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (self && message == WM_TIMER && wParam == kRetryTimer) {
    self->RefreshFromTimer();
    return 0;
  }
  return DefWindowProcW(hwnd, message, wParam, lParam);
}

void GhostWindow::EnsureWindow() {
  if (hwnd_) return;
  RegisterGhostClass();
  hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
                          kClassName, L"小花輸入法待用字", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, ModuleInstance(), this);
}

bool GhostWindow::EnsureText() {
  if (target_ && write_ && brush_) return true;
  if (!d2d_ && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d_))) return false;
  if (!write_ && FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                            reinterpret_cast<IUnknown**>(&write_)))) {
    return false;
  }
  if (!target_) {
    const D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(d2d_->CreateDCRenderTarget(&props, &target_))) return false;
    target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
  }
  return target_ && write_ && EnsureBrush(false);
}

bool GhostWindow::EnsureBrush(bool darkBackground) {
  if (brush_ && brushReady_ && darkBackground_ == darkBackground) return true;
  if (brush_) {
    brush_->Release();
    brush_ = nullptr;
  }
  if (!target_) return false;
  const D2D1_COLOR_F color = darkBackground ? D2D1::ColorF(0.92f, 0.92f, 0.90f, kGhostAlpha)
                                            : D2D1::ColorF(28.0f / 255.0f, 25.0f / 255.0f, 21.0f / 255.0f, kGhostAlpha);
  if (FAILED(target_->CreateSolidColorBrush(color, &brush_))) return false;
  darkBackground_ = darkBackground;
  brushReady_ = true;
  return brush_ != nullptr;
}

void GhostWindow::ReleaseText() {
  if (brush_) brush_->Release();
  if (format_) format_->Release();
  if (target_) target_->Release();
  if (write_) write_->Release();
  if (d2d_) d2d_->Release();
  brush_ = nullptr;
  format_ = nullptr;
  target_ = nullptr;
  write_ = nullptr;
  d2d_ = nullptr;
  face_.clear();
  sizeDip_ = 0;
  brushReady_ = false;
}

bool GhostWindow::EnsureFormat(const std::wstring& face, float sizeDip) {
  if (format_ && face_ == face && std::fabs(sizeDip_ - sizeDip) < 0.1f) return true;
  if (format_) {
    format_->Release();
    format_ = nullptr;
  }
  if (FAILED(write_->CreateTextFormat(face.c_str(), nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, sizeDip, L"zh-TW", &format_))) {
    if (face != L"Microsoft JhengHei UI") return EnsureFormat(L"Microsoft JhengHei UI", sizeDip);
    return false;
  }
  format_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  format_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
  face_ = face;
  sizeDip_ = sizeDip;
  return true;
}

LOGFONTW GhostWindow::ResolveFont(const RECT& caret) const {
  LOGFONTW font {};
  GUITHREADINFO gui {};
  gui.cbSize = sizeof(gui);
  if (GetGUIThreadInfo(GetCurrentThreadId(), &gui) && gui.hwndFocus) {
    const HFONT handle = reinterpret_cast<HFONT>(SendMessageW(gui.hwndFocus, WM_GETFONT, 0, 0));
    if (handle && GetObjectW(handle, sizeof(font), &font) == sizeof(font)) return font;
  }
  font.lfHeight = -std::max(12, static_cast<int>(caret.bottom - caret.top) - 2);
  font.lfWeight = FW_NORMAL;
  font.lfCharSet = DEFAULT_CHARSET;
  wcscpy_s(font.lfFaceName, L"Microsoft JhengHei UI");
  return font;
}

bool GhostWindow::MeasureTypedInk(const RECT& caret, RECT* ink) const {
  const int lineHeight = std::max(12, static_cast<int>(caret.bottom - caret.top));
  const int pad = std::max(4, lineHeight / 3);
  RECT band {};
  band.left = caret.left - std::max(48, lineHeight * 3);
  band.top = caret.top - pad;
  band.right = caret.left;
  band.bottom = caret.bottom + pad;
  const int width = band.right - band.left;
  const int height = band.bottom - band.top;
  if (width < 4 || height < 6) return false;

  HDC screen = GetDC(nullptr);
  if (!screen) return false;
  BITMAPINFO info {};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  HBITMAP dib = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  HDC memory = CreateCompatibleDC(screen);
  bool found = false;
  if (dib && memory && bits) {
    HGDIOBJ previous = SelectObject(memory, dib);
    if (BitBlt(memory, 0, 0, width, height, screen, band.left, band.top, SRCCOPY)) {
      const COLORREF background = GetPixel(screen, caret.left + std::max(12, lineHeight), caret.top + lineHeight / 2);
      const COLORREF bg = background == CLR_INVALID ? RGB(255, 255, 255) : background;
      // Notepad and Word often sit the first character close to the window edge.
      // The capture band then includes a border or caret: a thin stroke as tall as
      // the band. Using that height makes the suggestion much larger than the glyph.
      auto* pixels = static_cast<uint8_t*>(bits);
      const int bgLuma = Luma(bg);
      for (int x = 0; x < width; ++x) {
        int inkRows = 0;
        int minInk = height;
        int maxInk = -1;
        for (int y = 0; y < height; ++y) {
          const uint8_t* px = pixels + (y * width + x) * 4;
          if (std::abs(LumaRgb(px[2], px[1], px[0]) - bgLuma) < 46) continue;
          ++inkRows;
          minInk = std::min(minInk, y);
          maxInk = std::max(maxInk, y);
        }
        const bool spansBand = maxInk >= minInk && minInk <= pad && maxInk >= height - 1 - pad;
        if (!spansBand && inkRows * 4 < height * 3) continue;
        for (int y = 0; y < height; ++y) {
          uint8_t* px = pixels + (y * width + x) * 4;
          px[0] = GetBValue(bg);
          px[1] = GetGValue(bg);
          px[2] = GetRValue(bg);
        }
      }
      // Word draws a margin mark just above the first line. It is separate from
      // the glyph, but its top sits above the caret line and would otherwise set
      // the suggestion size. Keep only ink that meets the caret line.
      const int lineTop = pad;
      const int lineBottom = pad + lineHeight;
      std::vector<uint8_t> seen(static_cast<size_t>(width * height), 0);
      std::vector<int> stack;
      auto inkAt = [&](int x, int y) {
        const uint8_t* px = pixels + (y * width + x) * 4;
        return std::abs(LumaRgb(px[2], px[1], px[0]) - bgLuma) >= 46;
      };
      for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
          const int start = y * width + x;
          if (seen[static_cast<size_t>(start)] || !inkAt(x, y)) continue;
          stack.clear();
          stack.push_back(start);
          seen[static_cast<size_t>(start)] = 1;
          std::vector<int> component;
          bool touchesLine = false;
          while (!stack.empty()) {
            const int index = stack.back();
            stack.pop_back();
            component.push_back(index);
            const int cx = index % width;
            const int cy = index / width;
            if (cy >= lineTop && cy < lineBottom) touchesLine = true;
            for (int oy = -1; oy <= 1; ++oy) {
              for (int ox = -1; ox <= 1; ++ox) {
                if (ox == 0 && oy == 0) continue;
                const int nx = cx + ox;
                const int ny = cy + oy;
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                const int next = ny * width + nx;
                if (seen[static_cast<size_t>(next)] || !inkAt(nx, ny)) continue;
                seen[static_cast<size_t>(next)] = 1;
                stack.push_back(next);
              }
            }
          }
          if (touchesLine) continue;
          for (int index : component) {
            uint8_t* px = pixels + index * 4;
            px[0] = GetBValue(bg);
            px[1] = GetGValue(bg);
            px[2] = GetRValue(bg);
          }
        }
      }
      RECT local {};
      if (FindInk(pixels, width, height, width * 4, false, bg, &local)) {
        ink->left = band.left + local.left;
        ink->top = band.top + local.top;
        ink->right = band.left + local.right;
        ink->bottom = band.top + local.bottom;
        found = true;
      }
    }
    SelectObject(memory, previous);
  }
  if (memory) DeleteDC(memory);
  if (dib) DeleteObject(dib);
  ReleaseDC(nullptr, screen);
  return found;
}

bool GhostWindow::MeasureRenderedInk(const std::wstring& face, const std::wstring& text, float sizePx, int* inkHeight) {
  if (!EnsureFormat(face, sizePx) || !target_) return false;
  IDWriteTextLayout* layout = nullptr;
  if (FAILED(write_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format_, 4096.0f, 512.0f, &layout)) ||
      !layout) {
    return false;
  }
  DWRITE_TEXT_METRICS metrics {};
  layout->GetMetrics(&metrics);
  layout->Release();
  const int width = std::max(1, static_cast<int>(std::ceil(metrics.widthIncludingTrailingWhitespace)) + 2);
  const int height = std::max(1, static_cast<int>(std::ceil(metrics.height)) + 2);

  BITMAPINFO info {};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  HDC screen = GetDC(nullptr);
  HBITMAP dib = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  HDC memory = CreateCompatibleDC(screen);
  bool ok = false;
  if (screen && dib && memory && bits && SUCCEEDED(target_->BindDC(memory, &RECT{0, 0, width, height}))) {
    HGDIOBJ previous = SelectObject(memory, dib);
    if (SUCCEEDED(write_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format_,
                                           static_cast<float>(width), static_cast<float>(height), &layout)) &&
        layout) {
      target_->BeginDraw();
      target_->Clear(D2D1::ColorF(0, 0.0f));
      target_->DrawTextLayout(D2D1::Point2F(0, 0), layout, brush_, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
      if (SUCCEEDED(target_->EndDraw())) {
        RECT ink {};
        if (FindInk(static_cast<const uint8_t*>(bits), width, height, width * 4, true, RGB(0, 0, 0), &ink)) {
          *inkHeight = ink.bottom - ink.top;
          ok = true;
        }
      }
      layout->Release();
    }
    SelectObject(memory, previous);
  }
  if (memory) DeleteDC(memory);
  if (dib) DeleteObject(dib);
  if (screen) ReleaseDC(nullptr, screen);
  return ok;
}

float GhostWindow::FitSizeToInk(const std::wstring& face, const std::wstring& text, int targetInk) {
  float sizePx = static_cast<float>(std::max(8, targetInk));
  for (int i = 0; i < 6; ++i) {
    int ink = 0;
    if (!MeasureRenderedInk(face, text, sizePx, &ink) || ink < 1) break;
    if (std::abs(ink - targetInk) <= 1) break;
    sizePx *= static_cast<float>(targetInk) / static_cast<float>(ink);
    sizePx = std::clamp(sizePx, 8.0f, 96.0f);
  }
  return sizePx;
}

void GhostWindow::RefreshFromTimer() {
  if (pendingText_.empty()) {
    if (hwnd_) KillTimer(hwnd_, kRetryTimer);
    return;
  }
  refreshing_ = true;
  Show(pendingText_, pendingCaret_);
  refreshing_ = false;
}

void GhostWindow::Show(const std::wstring& text, const RECT& caret) {
  if (text.empty()) {
    Hide();
    return;
  }
  EnsureWindow();
  if (!hwnd_ || !EnsureText()) {
    Hide();
    return;
  }

  pendingText_ = text;
  pendingCaret_ = caret;
  if (!refreshing_) retries_ = 0;

  // Screen coordinates from the text store are pixels, so lay the ghost out in pixels.
  target_->SetDpi(96.0f, 96.0f);

  const LOGFONTW font = ResolveFont(caret);
  const int lineHeight = std::max(12, static_cast<int>(caret.bottom - caret.top));
  std::wstring face = font.lfFaceName[0] ? font.lfFaceName : L"Microsoft JhengHei UI";
  if (Dictionary* dict = SharedDictionary()) {
    dict->ReloadUserData();
    if (!dict->Settings().inputFont.empty()) face = Utf8ToWide(dict->Settings().inputFont);
  }

  RECT typedInk {};
  const bool haveInk = MeasureTypedInk(caret, &typedInk);
  float sizePx = sizeDip_ > 1.0f ? sizeDip_ : 0.0f;
  if (haveInk) {
    sizePx = FitSizeToInk(face, text, typedInk.bottom - typedInk.top);
    retries_ = kMaxRetries;
    KillTimer(hwnd_, kRetryTimer);
  } else {
    if (sizePx < 8.0f) {
      int fontPx = 0;
      if (font.lfHeight < 0) fontPx = -font.lfHeight;
      else if (font.lfHeight > 0) fontPx = font.lfHeight;
      if (fontPx < 8 || fontPx > lineHeight + 4) fontPx = std::max(12, lineHeight - 1);
      sizePx = static_cast<float>(fontPx);
    }
    if (retries_ < kMaxRetries) {
      ++retries_;
      SetTimer(hwnd_, kRetryTimer, 20, nullptr);
    } else {
      KillTimer(hwnd_, kRetryTimer);
    }
  }
  if (!EnsureFormat(face, sizePx)) {
    Hide();
    return;
  }

  IDWriteTextLayout* layout = nullptr;
  if (FAILED(write_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format_, 4096.0f, 512.0f, &layout)) ||
      !layout) {
    Hide();
    return;
  }
  DWRITE_TEXT_METRICS metrics {};
  layout->GetMetrics(&metrics);
  layout->Release();

  const int width = std::max(1, static_cast<int>(std::ceil(metrics.widthIncludingTrailingWhitespace)) + 2);
  const int textHeight = std::max(1, static_cast<int>(std::ceil(metrics.height)) + 2);
  const int height = std::max(lineHeight + 4, textHeight);
  HDC screenProbe = GetDC(nullptr);
  const COLORREF background = screenProbe ? GetPixel(screenProbe, caret.left + std::max(12, lineHeight), caret.top + lineHeight / 2)
                                          : RGB(255, 255, 255);
  if (screenProbe) ReleaseDC(nullptr, screenProbe);
  if (!EnsureBrush(Luma(background == CLR_INVALID ? RGB(255, 255, 255) : background) < 140)) {
    Hide();
    return;
  }

  BITMAPINFO info {};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  HDC screen = GetDC(nullptr);
  HBITMAP dib = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  HDC memory = CreateCompatibleDC(screen);
  if (!screen || !dib || !memory) {
    if (memory) DeleteDC(memory);
    if (dib) DeleteObject(dib);
    if (screen) ReleaseDC(nullptr, screen);
    Hide();
    return;
  }
  HGDIOBJ previous = SelectObject(memory, dib);

  const RECT bind {0, 0, width, height};
  bool painted = false;
  RECT ghostInk {};
  if (SUCCEEDED(target_->BindDC(memory, &bind))) {
    if (FAILED(write_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format_,
                                        static_cast<float>(width), static_cast<float>(height),
                                        &layout)) ||
        !layout) {
      layout = nullptr;
    } else {
      target_->BeginDraw();
      target_->Clear(D2D1::ColorF(0, 0.0f));
      target_->DrawTextLayout(D2D1::Point2F(0, 0), layout, brush_, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
      painted = SUCCEEDED(target_->EndDraw());
      layout->Release();
      if (painted && bits) FindInk(static_cast<const uint8_t*>(bits), width, height, width * 4, true, RGB(0, 0, 0), &ghostInk);
    }
  }

  if (painted) {
    POINT source {0, 0};
    SIZE size {width, height};
    POINT dest {caret.left, caret.top + (lineHeight - height) / 2};
    if (ghostInk.right > ghostInk.left) dest.x = caret.left - ghostInk.left;
    if (haveInk && ghostInk.bottom > ghostInk.top) dest.y = typedInk.top - ghostInk.top;
    BLENDFUNCTION blend {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(hwnd_, screen, &dest, &size, memory, &source, 0, &blend, ULW_ALPHA);
    SetWindowPos(hwnd_, HWND_TOPMOST, dest.x, dest.y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
  } else {
    Hide();
  }

  SelectObject(memory, previous);
  DeleteDC(memory);
  DeleteObject(dib);
  ReleaseDC(nullptr, screen);
}

void GhostWindow::Hide() {
  pendingText_.clear();
  retries_ = 0;
  if (hwnd_) {
    KillTimer(hwnd_, kRetryTimer);
    ShowWindow(hwnd_, SW_HIDE);
  }
}

}  // namespace wanyung
