#include "symbol_window.h"

#include "text_service.h"

#include <windowsx.h>

#include <algorithm>

namespace HsiaoHua {
namespace {

constexpr wchar_t kClassName[] = L"HsiaoHuaSymbolWindow";
constexpr wchar_t kWin10Title[] = L"致敬windows標點符號小鍵盤";
constexpr wchar_t kWin11Title[] = L"致敬Windows標點符號表";
constexpr int kPad = 5;
constexpr int kTitleH = 16;
constexpr int kWin10Gap = 2;
constexpr int kWin10KeyH = 22;
constexpr int kWin11Cell = 22;
constexpr int kWin11Pitch = 24;
constexpr int kWin11SideW = 108;
constexpr int kWin11CategoryH = 22;
constexpr int kWin11MenuItemH = 20;

struct SoftKey {
  const char* key;
  const wchar_t* label;
  const wchar_t* symbol;
  int row;
  int units;
  bool chrome;
};

const SoftKey kWin10Keys[] = {
    {"`", L"`", L"€", 0, 10, false},
    {"1", L"1", L"┌", 0, 10, false},
    {"2", L"2", L"┬", 0, 10, false},
    {"3", L"3", L"┐", 0, 10, false},
    {"4", L"4", L"〝", 0, 10, false},
    {"5", L"5", L"〞", 0, 10, false},
    {"6", L"6", L"‘", 0, 10, false},
    {"7", L"7", L"’", 0, 10, false},
    {"8", L"8", L"“", 0, 10, false},
    {"9", L"9", L"”", 0, 10, false},
    {"0", L"0", L"『", 0, 10, false},
    {"-", L"-", L"』", 0, 10, false},
    {"=", L"=", L"「", 0, 10, false},
    {"\\", L"\\", L"」", 0, 10, false},
    {"Backspace", L"←", L"", 0, 16, true},
    {"Tab", L"Tab", L"", 1, 14, true},
    {"q", L"Q", L"├", 1, 10, false},
    {"w", L"W", L"┼", 1, 10, false},
    {"e", L"E", L"┤", 1, 10, false},
    {"r", L"R", L"※", 1, 10, false},
    {"t", L"T", L"〈", 1, 10, false},
    {"y", L"Y", L"〉", 1, 10, false},
    {"u", L"U", L"《", 1, 10, false},
    {"i", L"I", L"》", 1, 10, false},
    {"o", L"O", L"【", 1, 10, false},
    {"p", L"P", L"】", 1, 10, false},
    {"[", L"[", L"〔", 1, 10, false},
    {"]", L"]", L"〕", 1, 10, false},
    {"Enter", L"Enter", L"", 1, 16, true},
    {"Caps", L"Caps", L"", 2, 16, true},
    {"a", L"A", L"└", 2, 10, false},
    {"s", L"S", L"┴", 2, 10, false},
    {"d", L"D", L"┘", 2, 10, false},
    {"f", L"F", L"○", 2, 10, false},
    {"g", L"G", L"●", 2, 10, false},
    {"h", L"H", L"↑", 2, 10, false},
    {"j", L"J", L"↓", 2, 10, false},
    {"k", L"K", L"！", 2, 10, false},
    {"l", L"L", L"：", 2, 10, false},
    {";", L";", L"；", 2, 10, false},
    {"'", L"'", L"、", 2, 10, false},
    {"Shift", L"Shift", L"", 3, 20, true},
    {"z", L"Z", L"—", 3, 10, false},
    {"x", L"X", L"│", 3, 10, false},
    {"c", L"C", L"◎", 3, 10, false},
    {"v", L"V", L"§", 3, 10, false},
    {"b", L"B", L"←", 3, 10, false},
    {"n", L"N", L"→", 3, 10, false},
    {"m", L"M", L"。", 3, 10, false},
    {",", L",", L"，", 3, 10, false},
    {".", L".", L"‧", 3, 10, false},
    {"/", L"/", L"？", 3, 10, false},
    {"Shift", L"Shift", L"", 3, 20, true},
    {"Ctrl", L"Ctrl", L"", 4, 14, true},
    {"Escape", L"Esc", L"", 4, 12, true},
    {"Alt", L"Alt", L"", 4, 12, true},
    {" ", L"", L"", 4, 70, true},
    {"Alt", L"Alt", L"", 4, 12, true},
    {"Ctrl", L"Ctrl", L"", 4, 16, true},
};

struct Category {
  const wchar_t* name;
  const wchar_t* symbols;
};

const Category kWin11Categories[] = {
    {L"標點符號",
     L"，、。．；：？！…‥·—–｜"
     L"（）｛｝［］【】《》〈〉「」『』"
     L"〔〕︵︶︷︸︹︺＃＆＊※§〃○●"
     L"△▲◎☆★◇◆□■▽▼㊣＿"
     L"￣ˍ˙‧"},
    {L"括號符號", L"（）｛｝［］【】《》〈〉「」『』〔〕︵︶︷︸︹︺︻︼︽︾︿﹀﹁﹂﹃﹄"},
    {L"一般符號", L"＃＆＊※§〃○●△▲◎☆★◇◆□■▽▼㊣＿￣ˍ"},
    {L"數學符號", L"＋－×÷±√＜＞＝≦≧≠∞≒≡～∩∪⊥∠∵∴"},
    {L"單位符號", L"＄￥￠￡％＠℃℉€㎜㎝㎞㎡㎎㎏㏄"},
    {L"表格符號", L"┌┬┐├┼┤└┴┘─│═╭╮╰╯"},
    {L"希臘字母", L"ΑΒΓΔΕΖΗΘΙΚΛΜΝΞΟΠΡΣΤΥΦΧΨΩαβγδεζηθικλμνξοπρστυφχψω"},
    {L"注音符號", L"ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎㄏㄐㄑㄒㄓㄔㄕㄖㄗㄘㄙㄚㄛㄜㄝㄞㄟㄠㄡㄢㄣㄤㄥㄦㄧㄨㄩ"},
};

ATOM RegisterSymbolClass() {
  static ATOM atom = 0;
  if (atom) return atom;
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = SymbolWindow::WndProc;
  wc.hInstance = ModuleInstance();
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = kClassName;
  atom = RegisterClassExW(&wc);
  return atom;
}

void DrawLabel(HDC hdc, const RECT& rect, const wchar_t* text, COLORREF color, int size, UINT format,
               const wchar_t* face = L"Microsoft JhengHei UI") {
  HFONT font = CreateFontW(size, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
  HGDIOBJ old = SelectObject(hdc, font);
  SetTextColor(hdc, color);
  SetBkMode(hdc, TRANSPARENT);
  RECT box = rect;
  DrawTextW(hdc, text, -1, &box, format | DT_SINGLELINE | DT_NOPREFIX);
  SelectObject(hdc, old);
  DeleteObject(font);
}

void FillKey(HDC hdc, const RECT& rect, COLORREF fill) {
  HBRUSH brush = CreateSolidBrush(fill);
  FillRect(hdc, &rect, brush);
  DeleteObject(brush);
  HPEN pen = CreatePen(PS_SOLID, 1, RGB(160, 160, 160));
  HGDIOBJ oldPen = SelectObject(hdc, pen);
  HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
  Rectangle(hdc, rect.left, rect.top, rect.right, rect.bottom);
  SelectObject(hdc, oldBrush);
  SelectObject(hdc, oldPen);
  DeleteObject(pen);
}

}  // namespace

SymbolWindow::SymbolWindow(TextService* owner) : owner_(owner) {}

SymbolWindow::~SymbolWindow() {
  if (hwnd_) DestroyWindow(hwnd_);
}

void SymbolWindow::EnsureWindow() {
  if (hwnd_) return;
  RegisterSymbolClass();
  hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, kClassName, kWin11Title,
                          WS_POPUP | WS_BORDER, 0, 0, 380, 146, nullptr, nullptr, ModuleInstance(),
                          this);
}

int Win10KeyWidth(int units) { return units * 2 + 2; }

int Win10RowWidth() {
  int width = 0;
  int count = 0;
  for (const SoftKey& cap : kWin10Keys) {
    if (cap.row != 0) break;
    if (count) width += kWin10Gap;
    width += Win10KeyWidth(cap.units);
    ++count;
  }
  return width;
}

int Win11SymbolCount(int category) {
  return static_cast<int>(wcslen(kWin11Categories[category].symbols));
}

void SymbolWindow::TableSize(int& width, int& height) const {
  if (table_ == "win10") {
    width = kPad + Win10RowWidth() + kPad;
    height = kPad + kTitleH + kWin10Gap + 5 * kWin10KeyH + 4 * kWin10Gap + kPad;
    return;
  }
  const int columns = category_ == 0 ? 14 : 12;
  const int rows = (std::max)(1, (Win11SymbolCount(category_) + columns - 1) / columns);
  width = kPad + 13 * kWin11Pitch + kWin11Cell + 8 + kWin11SideW + kPad;
  const int categoryTop = kPad + kTitleH + 4;
  const int symbolTop = categoryTop + 26;
  const int gridBottom = symbolTop + (rows - 1) * kWin11Pitch + kWin11Cell;
  const int sideBottom = categoryTop + 100;
  height = (std::max)(gridBottom, sideBottom) + kPad;
  if (categoryOpen_) {
    const int menuBottom = categoryTop + kWin11CategoryH + static_cast<int>(std::size(kWin11Categories)) * kWin11MenuItemH;
    height = (std::max)(height, menuBottom + kPad);
  }
}

void SymbolWindow::Place() {
  int width = 0;
  int height = 0;
  TableSize(width, height);
  RECT window{0, 0, width, height};
  AdjustWindowRectEx(&window, WS_POPUP | WS_BORDER, FALSE, WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE);
  width = window.right - window.left;
  height = window.bottom - window.top;
  RECT area = anchor_;
  if (area.right <= area.left || area.bottom <= area.top) {
    POINT point{};
    GetCursorPos(&point);
    area = RECT{point.x, point.y, point.x + 1, point.y + 16};
  }
  HMONITOR monitor = MonitorFromRect(&area, MONITOR_DEFAULTTONEAREST);
  MONITORINFO info{};
  info.cbSize = sizeof(info);
  GetMonitorInfoW(monitor, &info);
  const RECT work = info.rcWork;
  int x = area.left;
  int y = area.bottom + 4;
  if (x + width > work.right) x = work.right - width;
  if (y + height > work.bottom) y = area.top - height - 4;
  if (x < work.left) x = work.left;
  if (y < work.top) y = work.top;
  SetWindowPos(hwnd_, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void SymbolWindow::Show(const std::string& table, const RECT& anchor) {
  EnsureWindow();
  table_ = table == "win11" ? "win11" : "win10";
  SetWindowTextW(hwnd_, table_ == "win10" ? kWin10Title : kWin11Title);
  category_ = 0;
  categoryOpen_ = false;
  anchor_ = anchor;
  Place();
  InvalidateRect(hwnd_, nullptr, TRUE);
}

void SymbolWindow::Hide() {
  if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
  categoryOpen_ = false;
}

const wchar_t* SymbolWindow::Win10Symbol(const std::string& key) const {
  for (const SoftKey& cap : kWin10Keys) {
    if (!cap.chrome && key == cap.key) return cap.symbol;
  }
  return nullptr;
}

bool SymbolWindow::Win10Chooses(const std::string& key) const {
  return table_ == "win10" && Win10Symbol(key) != nullptr;
}

void SymbolWindow::Choose(const std::wstring& symbol) {
  if (owner_ && !symbol.empty()) owner_->InsertSymbol(symbol);
  if (table_ != "win11") Hide();
}

bool SymbolWindow::HandleKey(const std::string& key, bool shift, bool ctrl, bool alt) {
  if (!IsOpen()) return false;
  if (key == "Escape") {
    Hide();
    return true;
  }
  if (ctrl && alt && key == ",") {
    Hide();
    return true;
  }
  if (table_ == "win10") {
    if (ctrl || alt) return key.size() == 1 || key == "Escape";
    if (const wchar_t* symbol = Win10Symbol(key)) {
      Choose(symbol);
      return true;
    }
    (void)shift;
    return key == "Backspace" || key == "Enter" || key == " " || key == "Tab" || key.size() == 1;
  }
  return key == "Escape";
}

void SymbolWindow::LayoutHits() {
  hits_.clear();
  RECT client{};
  GetClientRect(hwnd_, &client);
  Hit close;
  close.rect = {client.right - kPad - 16, kPad, client.right - kPad, kPad + kTitleH};
  close.action = "close";
  close.label = L"×";
  hits_.push_back(close);

  if (table_ == "win10") {
    const int top = kPad + kTitleH + kWin10Gap;
    int row = -1;
    int x = kPad;
    int y = top;
    int enterLeft = 0;
    for (const SoftKey& cap : kWin10Keys) {
      if (cap.row != row) {
        row = cap.row;
        x = kPad;
        y = top + row * (kWin10KeyH + kWin10Gap);
      }
      const int width = Win10KeyWidth(cap.units);
      Hit hit;
      hit.label = cap.label;
      hit.symbol = cap.symbol;
      hit.chrome = cap.chrome;
      hit.action = cap.chrome ? "chrome" : "";
      if (std::string(cap.key) == "Enter") {
        enterLeft = client.right - kPad - width;
        hit.rect = {enterLeft, y, enterLeft + width, y + kWin10KeyH * 2 + kWin10Gap};
        hits_.push_back(hit);
        continue;
      }
      hit.rect = {x, y, x + width, y + kWin10KeyH};
      hits_.push_back(hit);
      x += width + kWin10Gap;
    }
    return;
  }

  const int categoryTop = kPad + kTitleH + 4;
  Hit category;
  category.rect = {kPad + 64, categoryTop, kPad + 64 + 168, categoryTop + kWin11CategoryH};
  category.action = "category";
  category.label = kWin11Categories[category_].name;
  hits_.push_back(category);

  const wchar_t* symbols = kWin11Categories[category_].symbols;
  int index = 0;
  const int columns = category_ == 0 ? 14 : 12;
  const int symbolTop = categoryTop + 26;
  for (const wchar_t* cursor = symbols; *cursor; ++cursor, ++index) {
    Hit hit;
    const int col = index % columns;
    const int row = index / columns;
    const int x = kPad + col * kWin11Pitch;
    const int y = symbolTop + row * kWin11Pitch;
    hit.rect = {x, y, x + kWin11Cell, y + kWin11Cell};
    hit.symbol = std::wstring(1, *cursor);
    hits_.push_back(hit);
  }

  struct Side {
    const char* action;
    const wchar_t* label;
    RECT rect;
  };
  const int right = client.right - kPad;
  const int sideLeft = right - kWin11SideW;
  const Side sides[] = {
      {"bs", L"BS", {sideLeft, categoryTop, sideLeft + 50, categoryTop + 22}},
      {"del", L"Del", {sideLeft + 54, categoryTop, right, categoryTop + 22}},
      {"enter", L"Enter", {sideLeft, categoryTop + 26, sideLeft + 50, categoryTop + 48}},
      {"esc", L"Esc", {sideLeft + 54, categoryTop + 26, right, categoryTop + 48}},
      {"space", L"Space", {sideLeft, categoryTop + 52, right, categoryTop + 74}},
      {"left", L"←", {sideLeft, categoryTop + 78, sideLeft + 24, categoryTop + 100}},
      {"right", L"→", {sideLeft + 28, categoryTop + 78, sideLeft + 52, categoryTop + 100}},
      {"up", L"↑", {sideLeft + 56, categoryTop + 78, sideLeft + 80, categoryTop + 100}},
      {"down", L"↓", {sideLeft + 84, categoryTop + 78, right, categoryTop + 100}},
  };
  for (const Side& side : sides) {
    Hit hit;
    hit.rect = side.rect;
    hit.action = side.action;
    hit.label = side.label;
    hits_.push_back(hit);
  }

  if (categoryOpen_) {
    for (int i = 0; i < static_cast<int>(std::size(kWin11Categories)); ++i) {
      Hit item;
      item.rect = {category.rect.left, category.rect.bottom + i * kWin11MenuItemH, category.rect.right,
                   category.rect.bottom + kWin11MenuItemH + i * kWin11MenuItemH};
      item.action = "pick-category";
      item.symbol = std::to_wstring(i);
      item.label = kWin11Categories[i].name;
      hits_.push_back(item);
    }
  }
}

void SymbolWindow::Paint(HDC hdc) {
  LayoutHits();
  RECT client{};
  GetClientRect(hwnd_, &client);
  HBRUSH background = CreateSolidBrush(RGB(236, 236, 236));
  FillRect(hdc, &client, background);
  DeleteObject(background);

  DrawLabel(hdc, RECT{kPad, kPad, client.right - kPad - 18, kPad + kTitleH},
            table_ == "win10" ? kWin10Title : kWin11Title, RGB(20, 20, 20), 14, DT_LEFT | DT_VCENTER);
  DrawLabel(hdc, hits_.front().rect, L"×", RGB(20, 20, 20), table_ == "win10" ? 12 : 16, DT_CENTER | DT_VCENTER);

  if (table_ == "win10") {
    for (size_t i = 1; i < hits_.size(); ++i) {
      const Hit& hit = hits_[i];
      FillKey(hdc, hit.rect, hit.chrome ? RGB(226, 226, 226) : RGB(250, 250, 250));
      if (hit.chrome) {
        DrawLabel(hdc, hit.rect, hit.label.c_str(), RGB(70, 70, 70), 9, DT_CENTER | DT_VCENTER);
        continue;
      }
      RECT label = hit.rect;
      label.left += 2;
      label.bottom = label.top + 9;
      DrawLabel(hdc, label, hit.label.c_str(), RGB(0, 128, 128), 8, DT_LEFT | DT_VCENTER);
      RECT symbol = hit.rect;
      symbol.top += 7;
      DrawLabel(hdc, symbol, hit.symbol.c_str(), RGB(20, 20, 20), 12, DT_CENTER | DT_VCENTER, L"PMingLiU");
    }
    return;
  }

  const int categoryTop = kPad + kTitleH + 4;
  DrawLabel(hdc, RECT{kPad, categoryTop, kPad + 60, categoryTop + 22}, L"符號類別", RGB(20, 20, 20), 13, DT_LEFT | DT_VCENTER);
  FillKey(hdc, hits_[1].rect, RGB(255, 255, 255));
  RECT categoryText = hits_[1].rect;
  categoryText.left += 6;
  categoryText.right -= 16;
  DrawLabel(hdc, categoryText, kWin11Categories[category_].name, RGB(20, 20, 20), 13, DT_LEFT | DT_VCENTER);
  RECT arrow = hits_[1].rect;
  arrow.left = arrow.right - 18;
  DrawLabel(hdc, arrow, L"▾", RGB(40, 40, 40), 12, DT_CENTER | DT_VCENTER);

  for (const Hit& hit : hits_) {
    if (hit.symbol.empty() || !hit.action.empty()) continue;
    DrawLabel(hdc, hit.rect, hit.symbol.c_str(), RGB(20, 20, 20), 16, DT_CENTER | DT_VCENTER, L"Microsoft JhengHei UI");
  }
  for (const Hit& hit : hits_) {
    if (hit.action != "bs" && hit.action != "del" && hit.action != "enter" && hit.action != "esc" &&
        hit.action != "space" && hit.action != "left" && hit.action != "right" && hit.action != "up" &&
        hit.action != "down") {
      continue;
    }
    FillKey(hdc, hit.rect, RGB(248, 248, 248));
    DrawLabel(hdc, hit.rect, hit.label.c_str(), RGB(20, 20, 20), 12, DT_CENTER | DT_VCENTER);
  }
  if (categoryOpen_) {
    for (const Hit& hit : hits_) {
      if (hit.action != "pick-category") continue;
      FillKey(hdc, hit.rect, RGB(255, 255, 255));
      RECT text = hit.rect;
      text.left += 6;
      DrawLabel(hdc, text, hit.label.c_str(), RGB(20, 20, 20), 13, DT_LEFT | DT_VCENTER);
    }
  }
}

void SymbolWindow::OnClick(int x, int y) {
  LayoutHits();
  POINT point{x, y};
  for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
    const Hit& hit = *it;
    if (!PtInRect(&hit.rect, point)) continue;
    if (hit.action == "close" || hit.action == "esc") {
      Hide();
      return;
    }
    if (hit.action == "category") {
      categoryOpen_ = !categoryOpen_;
      Place();
      InvalidateRect(hwnd_, nullptr, TRUE);
      return;
    }
    if (hit.action == "pick-category") {
      category_ = std::stoi(hit.symbol);
      categoryOpen_ = false;
      Place();
      InvalidateRect(hwnd_, nullptr, TRUE);
      return;
    }
    if (hit.action == "bs" || hit.action == "del" || hit.action == "enter" || hit.action == "space" ||
        hit.action == "left" || hit.action == "right" || hit.action == "up" || hit.action == "down") {
      if (owner_) owner_->SendSymbolEdit(hit.action);
      return;
    }
    if (hit.action == "chrome") {
      if (hit.label == L"Esc") Hide();
      return;
    }
    if (!hit.symbol.empty()) Choose(hit.symbol);
    return;
  }
}

LRESULT CALLBACK SymbolWindow::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  SymbolWindow* self = nullptr;
  if (message == WM_NCCREATE) {
    auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
    self = static_cast<SymbolWindow*>(create->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
  } else {
    self = reinterpret_cast<SymbolWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
  switch (message) {
    case WM_PAINT: {
      PAINTSTRUCT paint{};
      HDC hdc = BeginPaint(hwnd, &paint);
      self->Paint(hdc);
      EndPaint(hwnd, &paint);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_LBUTTONUP:
      self->OnClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_MOUSEACTIVATE:
      return MA_NOACTIVATE;
    case WM_APP + 41:
      if (self->owner_) {
        self->owner_->ApplySymbolPadKey(static_cast<DWORD>(wParam), (lParam & 1) != 0, (lParam & 2) != 0);
      }
      return 0;
    default:
      return DefWindowProcW(hwnd, message, wParam, lParam);
  }
}

}  // namespace HsiaoHua
