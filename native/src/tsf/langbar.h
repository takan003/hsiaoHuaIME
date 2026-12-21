#pragma once

#include <ctfutb.h>
#include <msctf.h>
#include <windows.h>

#include <string>
#include <vector>

namespace HsiaoHua {

class TextService;

class LangBarButton : public ITfLangBarItemButton, public ITfSource {
 public:
  explicit LangBarButton(TextService* owner);

  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
  STDMETHODIMP_(ULONG) AddRef() override;
  STDMETHODIMP_(ULONG) Release() override;

  STDMETHODIMP GetInfo(TF_LANGBARITEMINFO* info) override;
  STDMETHODIMP GetStatus(DWORD* status) override;
  STDMETHODIMP Show(BOOL show) override;
  STDMETHODIMP GetTooltipString(BSTR* tooltip) override;

  STDMETHODIMP OnClick(TfLBIClick click, POINT pt, const RECT* area) override;
  STDMETHODIMP InitMenu(ITfMenu* menu) override;
  STDMETHODIMP OnMenuSelect(UINT id) override;
  STDMETHODIMP GetIcon(HICON* icon) override;
  STDMETHODIMP GetText(BSTR* text) override;

  STDMETHODIMP AdviseSink(REFIID riid, IUnknown* unknown, DWORD* cookie) override;
  STDMETHODIMP UnadviseSink(DWORD cookie) override;

  void Refresh();

 private:
  ~LangBarButton();

  LONG refCount_ = 1;
  TextService* owner_;
  std::vector<ITfLangBarItemSink*> sinks_;
  DWORD lastRightClickTick_ = 0;
};

}  // namespace HsiaoHua
