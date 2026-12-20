#pragma once

#include "engine/composer.h"

#include <windows.h>

namespace wanyung {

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

  TextService* owner_;
  HWND hwnd_ = nullptr;
  ComposerState state_;
  bool modeOnly_ = false;
};

}  // namespace wanyung
