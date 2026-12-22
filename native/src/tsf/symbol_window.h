#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace HsiaoHua {

class TextService;

class SymbolWindow {
 public:
  explicit SymbolWindow(TextService* owner);
  ~SymbolWindow();

  void Show(const std::string& table, const RECT& anchor);
  void Hide();
  HWND Hwnd() const { return hwnd_; }
  bool IsOpen() const { return hwnd_ && IsWindowVisible(hwnd_); }
  const std::string& Table() const { return table_; }
  bool HandleKey(const std::string& key, bool shift, bool ctrl, bool alt);
  bool Win10Chooses(const std::string& key) const;
  void Choose(const std::wstring& symbol);

  static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

 private:
  struct Hit {
    RECT rect{};
    std::wstring symbol;
    std::wstring label;
    std::string action;
    bool chrome = false;
  };

  void EnsureWindow();
  void Paint(HDC hdc);
  void OnClick(int x, int y);
  void LayoutHits();
  void Place();
  void TableSize(int& width, int& height) const;
  const wchar_t* Win10Symbol(const std::string& key) const;

  TextService* owner_;
  HWND hwnd_ = nullptr;
  std::string table_ = "win10";
  int category_ = 0;
  bool categoryOpen_ = false;
  RECT anchor_{};
  std::vector<Hit> hits_;
};

}  // namespace HsiaoHua
