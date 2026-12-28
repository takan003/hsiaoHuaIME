#include "langbar.h"

#include "guids.h"
#include "ime_ui.h"
#include "text_service.h"

#include <ctffunc.h>

#include "../../resources/resource.h"

namespace HsiaoHua {

LangBarButton::LangBarButton(TextService* owner) : owner_(owner) {}

LangBarButton::~LangBarButton() {
  for (auto* sink : sinks_) sink->Release();
}

STDMETHODIMP LangBarButton::QueryInterface(REFIID riid, void** ppv) {
  if (!ppv) return E_INVALIDARG;
  if (riid == IID_IUnknown || riid == IID_ITfLangBarItem || riid == IID_ITfLangBarItemButton) {
    *ppv = static_cast<ITfLangBarItemButton*>(this);
  } else if (riid == IID_ITfSource) {
    *ppv = static_cast<ITfSource*>(this);
  } else {
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  AddRef();
  return S_OK;
}

STDMETHODIMP_(ULONG) LangBarButton::AddRef() { return InterlockedIncrement(&refCount_); }

STDMETHODIMP_(ULONG) LangBarButton::Release() {
  const ULONG count = InterlockedDecrement(&refCount_);
  if (count == 0) delete this;
  return count;
}

STDMETHODIMP LangBarButton::GetInfo(TF_LANGBARITEMINFO* info) {
  if (!info) return E_INVALIDARG;
  info->clsidService = CLSID_HsiaoHuaTextService;
  info->guidItem = GUID_LBI_INPUTMODE;
  info->dwStyle = TF_LBI_STYLE_BTN_BUTTON | TF_LBI_STYLE_SHOWNINTRAY | TF_LBI_STYLE_TEXTCOLORICON;
  info->ulSort = 0;
  wcscpy_s(info->szDescription, L"小花輸入法");
  return S_OK;
}

STDMETHODIMP LangBarButton::GetStatus(DWORD* status) {
  if (!status) return E_INVALIDARG;
  *status = 0;
  return S_OK;
}

STDMETHODIMP LangBarButton::Show(BOOL) { return S_OK; }

STDMETHODIMP LangBarButton::GetTooltipString(BSTR* tooltip) {
  if (!tooltip) return E_INVALIDARG;
  const bool english = owner_ && owner_->IsEnglishMode();
  const bool fullWidth = owner_ && owner_->IsFullWidth();
  if (english) {
    *tooltip = SysAllocString(fullWidth ? L"英文全形，Shift+空白切回半形" : L"英文半形，Shift+空白切到全形");
  } else {
    *tooltip = SysAllocString(fullWidth ? L"中文全形，Shift+空白切回半形" : L"中文半形，Shift+空白切到全形");
  }
  return *tooltip ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP LangBarButton::OnClick(TfLBIClick click, POINT pt, const RECT*) {
  if (click == TF_LBI_CLK_RIGHT) {
    lastRightClickTick_ = GetTickCount();
    ShowInputModeMenu(pt);
    lastRightClickTick_ = GetTickCount();
    return S_OK;
  }
  if (click != TF_LBI_CLK_LEFT) return S_OK;
  if ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0) return S_OK;
  if (lastRightClickTick_ != 0 && GetTickCount() - lastRightClickTick_ < 800) return S_OK;
  if (owner_) owner_->ToggleInputMode();
  return S_OK;
}

STDMETHODIMP LangBarButton::InitMenu(ITfMenu* menu) {
  if (!menu) return E_INVALIDARG;
  menu->AddMenuItem(kMenuSettings, 0, nullptr, nullptr, L"設定", 2, nullptr);
  menu->AddMenuItem(kMenuAbout, 0, nullptr, nullptr, L"說明", 2, nullptr);
  return S_OK;
}

STDMETHODIMP LangBarButton::OnMenuSelect(UINT id) {
  HandleInputModeMenuCommand(id);
  return S_OK;
}

bool UsesLightTaskbar() {
  DWORD light = 1;
  DWORD size = sizeof(light);
  if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                   L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size) != ERROR_SUCCESS) {
    return true;
  }
  return light != 0;
}

STDMETHODIMP LangBarButton::GetIcon(HICON* icon) {
  if (!icon) return E_INVALIDARG;
  const bool english = owner_ && owner_->IsEnglishMode();
  const bool fullWidth = owner_ && owner_->IsFullWidth();
  const bool lightTaskbar = UsesLightTaskbar();
  const int size = GetSystemMetrics(SM_CXSMICON);
  int resourceId = 0;
  if (lightTaskbar) {
    resourceId = english ? (fullWidth ? IDI_MODE_EN_FULL : IDI_MODE_EN_HALF)
                         : (fullWidth ? IDI_MODE_ZH_FULL : IDI_MODE_ZH_HALF);
  } else {
    resourceId = english ? (fullWidth ? IDI_MODE_EN_FULL_DARK : IDI_MODE_EN_HALF_DARK)
                         : (fullWidth ? IDI_MODE_ZH_FULL_DARK : IDI_MODE_ZH_HALF_DARK);
  }
  *icon = static_cast<HICON>(LoadImageW(ModuleInstance(), MAKEINTRESOURCEW(resourceId), IMAGE_ICON, size, size,
                                        LR_DEFAULTCOLOR));
  return *icon ? S_OK : E_FAIL;
}

STDMETHODIMP LangBarButton::GetText(BSTR* text) {
  if (!text) return E_INVALIDARG;
  const bool english = owner_ && owner_->IsEnglishMode();
  *text = SysAllocString(english ? L"英" : L"中");
  return *text ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP LangBarButton::AdviseSink(REFIID riid, IUnknown* unknown, DWORD* cookie) {
  if (!cookie || !unknown) return E_INVALIDARG;
  if (riid != IID_ITfLangBarItemSink) return E_INVALIDARG;
  if (!sinks_.empty()) return E_UNEXPECTED;
  ITfLangBarItemSink* sink = nullptr;
  if (FAILED(unknown->QueryInterface(IID_ITfLangBarItemSink, reinterpret_cast<void**>(&sink))) || !sink) {
    return E_NOINTERFACE;
  }
  sinks_.push_back(sink);
  *cookie = 1;
  return S_OK;
}

STDMETHODIMP LangBarButton::UnadviseSink(DWORD cookie) {
  if (cookie != 1 || sinks_.empty()) return E_INVALIDARG;
  sinks_.front()->Release();
  sinks_.clear();
  return S_OK;
}

void LangBarButton::Refresh() {
  for (auto* sink : sinks_) sink->OnUpdate(TF_LBI_ICON | TF_LBI_TEXT | TF_LBI_TOOLTIP);
}

}  // namespace HsiaoHua
