#pragma once

#include "engine/composer.h"

#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>

namespace HsiaoHua {

class TextService;

class CandidateWindow {
 public:
  explicit CandidateWindow(TextService* owner);
  ~CandidateWindow();

  void Show(const ComposerState& state, const RECT& anchor);
  void Hide();
  bool ShowingMode() const { return modeOnly_ && hwnd_ && IsWindowVisible(hwnd_); }
  void ShowMode(const std::string& mode);

  static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

 private:
  void EnsureWindow();
  void Paint(HDC hdc);
  void OnClick(int x, int y);
  bool EnsureText();
  bool EnsureFont();
  void ReleaseText();
  std::wstring face_;
  IDWriteTextLayout* CreateLineLayout(const std::wstring& text, float width, float height);
  float MeasureText(const std::wstring& text);
  int ContentWidth(int maxWidth);
  void DrawTextLine(const std::wstring& text, const RECT& row);

  TextService* owner_;
  HWND hwnd_ = nullptr;
  ComposerState state_;
  bool modeOnly_ = false;
  ID2D1Factory* d2d_ = nullptr;
  IDWriteFactory* write_ = nullptr;
  ID2D1DCRenderTarget* target_ = nullptr;
  IDWriteTextFormat* format_ = nullptr;
  ID2D1SolidColorBrush* brush_ = nullptr;
};

}  // namespace HsiaoHua
