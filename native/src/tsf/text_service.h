#pragma once

#include "candidate_window.h"
#include "engine/composer.h"
#include "engine/dictionary.h"
#include "langbar.h"
#include "symbol_window.h"

#include <msctf.h>
#include <windows.h>

namespace HsiaoHua {

class TextService : public ITfTextInputProcessorEx,
                    public ITfThreadMgrEventSink,
                    public ITfKeyEventSink,
                    public ITfCompositionSink,
                    public ITfDisplayAttributeProvider {
 public:
  TextService();
  ~TextService();

  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
  STDMETHODIMP_(ULONG) AddRef() override;
  STDMETHODIMP_(ULONG) Release() override;

  STDMETHODIMP Activate(ITfThreadMgr* threadMgr, TfClientId clientId) override;
  STDMETHODIMP Deactivate() override;
  STDMETHODIMP ActivateEx(ITfThreadMgr* threadMgr, TfClientId clientId, DWORD flags) override;

  STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr* docMgr) override;
  STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr* docMgr) override;
  STDMETHODIMP OnSetFocus(ITfDocumentMgr* focus, ITfDocumentMgr* prevFocus) override;
  STDMETHODIMP OnPushContext(ITfContext* context) override;
  STDMETHODIMP OnPopContext(ITfContext* context) override;

  STDMETHODIMP OnSetFocus(BOOL foreground) override;
  STDMETHODIMP OnTestKeyDown(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) override;
  STDMETHODIMP OnKeyDown(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) override;
  STDMETHODIMP OnTestKeyUp(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) override;
  STDMETHODIMP OnKeyUp(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) override;
  STDMETHODIMP OnPreservedKey(ITfContext* context, REFGUID guid, BOOL* eaten) override;

  STDMETHODIMP OnCompositionTerminated(TfEditCookie cookie, ITfComposition* composition) override;

  STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** enumInfo) override;
  STDMETHODIMP GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** info) override;

  void ChooseCandidate(int index);
  void PageCandidates(int delta);
  void InsertSymbol(const std::wstring& symbol);
  void SendSymbolEdit(const std::string& action);
  void ToggleSymbolTable();
  bool EatSymbolPadKey(DWORD vk, bool keyDown, bool keyUp);
  bool ArmSymbolPadKey(DWORD vk, bool keyDown, bool keyUp);
  bool SymbolPadSwallowing(DWORD vk) const { return swallowVk_ != 0 && swallowVk_ == vk; }
  void ApplySymbolPadKey(DWORD vk, bool ctrl, bool alt);
  HWND SymbolPadHwnd() const { return symbols_ ? symbols_->Hwnd() : nullptr; }
  void OnShiftKey(bool keyUp, WPARAM vk, bool lowLevel = false);
  bool HandleSpaceHotkey(bool keyDown, bool keyUp);
  void NoteKeyDuringShift();
  void ToggleInputMode();
  bool IsEnglishMode() const;
  bool IsFullWidth() const;
  bool PasswordInputActive() const { return passwordInput_; }
  TfClientId ClientId() const { return clientId_; }
  ITfContext* FocusContext() const { return focusContext_; }

  HRESULT ApplyState(TfEditCookie cookie, ITfContext* context, const ComposerState& state);

 private:
  bool InitKeySink();
  void UninitKeySink();
  bool InitLangBar();
  void UninitLangBar();
  void RefreshLangBar();
  void SyncConversionMode();
  bool InitThreadSink();
  void UninitThreadSink();
  void SetFocusContext(ITfDocumentMgr* docMgr);
  void EnsureFocusContext();
  bool IsPasswordInput(ITfContext* context);
  bool IsKeyboardDisabled() const;
  void ToggleShiftTap();
  KeyEvent TranslateKey(WPARAM wParam, LPARAM lParam) const;
  bool HandleKey(ITfContext* context, WPARAM wParam, LPARAM lParam, bool keyUp, bool apply);
  void RequestApply(ITfContext* context, const ComposerState& state);
  void EnsureComposition(TfEditCookie cookie, ITfContext* context);
  void SetCompositionText(TfEditCookie cookie, const std::wstring& text);
  void EndComposition(TfEditCookie cookie);
  void InsertText(TfEditCookie cookie, ITfContext* context, const std::wstring& text);
  void ApplyDisplayAttribute(TfEditCookie cookie, ITfContext* context, const ComposerState& state);
  void SetCompositionCaret(TfEditCookie cookie, ITfContext* context, int offset);
  void SetSelectionToRangeEnd(TfEditCookie cookie, ITfContext* context, ITfRange* range);
  void FinishComposition(TfEditCookie cookie, ITfContext* context);
  RECT CompositionRect(TfEditCookie cookie, ITfContext* context);

  LONG refCount_ = 1;
  ITfThreadMgr* threadMgr_ = nullptr;
  TfClientId clientId_ = TF_CLIENTID_NULL;
  ITfContext* focusContext_ = nullptr;
  ITfComposition* composition_ = nullptr;
  DWORD threadSinkCookie_ = TF_INVALID_COOKIE;
  DWORD displayAtom_ = TF_INVALID_GUIDATOM;
  DWORD selectedAtom_ = TF_INVALID_GUIDATOM;
  HHOOK keyboardHook_ = nullptr;
  HHOOK lowLevelHook_ = nullptr;
  DWORD lastSymbolToggle_ = 0;
  UINT swallowVk_ = 0;
  DWORD lastShiftRelease_ = 0;
  bool shiftDown_ = false;
  bool otherKeyDuringShift_ = false;
  bool spaceHotkeyDown_ = false;
  bool endingComposition_ = false;
  bool passwordInput_ = false;
  Composer* composer_ = nullptr;
  CandidateWindow* candidates_ = nullptr;
  SymbolWindow* symbols_ = nullptr;
  LangBarButton* langBar_ = nullptr;
};

HRESULT CreateTextService(REFIID riid, void** ppv);
void DllAddRef();
void DllRelease();
void SetModuleInstance(HINSTANCE instance);
HINSTANCE ModuleInstance();
Dictionary* SharedDictionary();

}  // namespace HsiaoHua
