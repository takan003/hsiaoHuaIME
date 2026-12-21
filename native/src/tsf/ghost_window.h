#pragma once

#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>

#include <string>

namespace wanyung {

class GhostWindow {
 public:
  GhostWindow();
  ~GhostWindow();

  void Show(const std::wstring& text, const RECT& caret);
  void Hide();
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

 private:

  void EnsureWindow();
  bool EnsureText();
  void ReleaseText();
  bool EnsureFormat(const std::wstring& face, float sizeDip);
  bool EnsureBrush(bool darkBackground);
  LOGFONTW ResolveFont(const RECT& caret) const;
  bool MeasureTypedInk(const RECT& caret, RECT* ink) const;
  bool MeasureRenderedInk(const std::wstring& face, const std::wstring& text, float sizePx, int* inkHeight);
  float FitSizeToInk(const std::wstring& face, const std::wstring& text, int targetInk);
  void RefreshFromTimer();

  HWND hwnd_ = nullptr;
  ID2D1Factory* d2d_ = nullptr;
  IDWriteFactory* write_ = nullptr;
  ID2D1DCRenderTarget* target_ = nullptr;
  IDWriteTextFormat* format_ = nullptr;
  ID2D1SolidColorBrush* brush_ = nullptr;
  std::wstring face_;
  float sizeDip_ = 0;
  bool darkBackground_ = false;
  bool brushReady_ = false;
  std::wstring pendingText_;
  RECT pendingCaret_ {};
  int retries_ = 0;
  bool refreshing_ = false;
};

}  // namespace wanyung
