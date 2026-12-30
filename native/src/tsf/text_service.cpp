#include "text_service.h"

#include "engine/utf8.h"
#include "guids.h"
#include "ime_ui.h"

#include <InputScope.h>
#include <algorithm>
#include <mutex>
#include <objbase.h>
#include <oleauto.h>
#include <string>

namespace HsiaoHua {
namespace {

std::mutex g_dictMutex;
Dictionary g_dictionary;
bool g_dictionaryTried = false;
bool g_dictionaryOk = false;

thread_local TextService* g_activeService = nullptr;

std::wstring DictPath() {
  wchar_t module[MAX_PATH] = {};
  GetModuleFileNameW(ModuleInstance(), module, MAX_PATH);
  std::wstring path(module);
  const auto slash = path.find_last_of(L"\\/");
  if (slash != std::wstring::npos) path.resize(slash + 1);
  path += L"dict.bin";
  return path;
}

class EditSession : public ITfEditSession {
 public:
  EditSession(TextService* service, ITfContext* context, ComposerState state)
      : service_(service), context_(context), state_(std::move(state)) {
    service_->AddRef();
    context_->AddRef();
  }
  ~EditSession() {
    context_->Release();
    service_->Release();
  }
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_INVALIDARG;
    if (riid == IID_IUnknown || riid == IID_ITfEditSession) {
      *ppv = static_cast<ITfEditSession*>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refCount_); }
  STDMETHODIMP_(ULONG) Release() override {
    const ULONG count = InterlockedDecrement(&refCount_);
    if (count == 0) delete this;
    return count;
  }
  STDMETHODIMP DoEditSession(TfEditCookie cookie) override { return service_->ApplyState(cookie, context_, state_); }

 private:
  LONG refCount_ = 1;
  TextService* service_;
  ITfContext* context_;
  ComposerState state_;
};

class DisplayAttributeInfo : public ITfDisplayAttributeInfo {
 public:
  explicit DisplayAttributeInfo(int kind) : kind_(kind) {}

  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_INVALIDARG;
    if (riid == IID_IUnknown || riid == IID_ITfDisplayAttributeInfo) {
      *ppv = static_cast<ITfDisplayAttributeInfo*>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refCount_); }
  STDMETHODIMP_(ULONG) Release() override {
    const ULONG count = InterlockedDecrement(&refCount_);
    if (count == 0) delete this;
    return count;
  }
  STDMETHODIMP GetGUID(GUID* guid) override {
    if (!guid) return E_INVALIDARG;
    *guid = kind_ == 1 ? GUID_HsiaoHuaSelectedAttribute : GUID_HsiaoHuaDisplayAttribute;
    return S_OK;
  }
  STDMETHODIMP GetDescription(BSTR* description) override {
    if (!description) return E_INVALIDARG;
    *description = SysAllocString(kind_ == 1 ? L"小花輸入法選字" : L"小花輸入法組字");
    return *description ? S_OK : E_OUTOFMEMORY;
  }
  STDMETHODIMP GetAttributeInfo(TF_DISPLAYATTRIBUTE* attr) override {
    if (!attr) return E_INVALIDARG;
    attr->crText.type = TF_CT_NONE;
    attr->crText.cr = 0;
    attr->crBk.type = kind_ == 1 ? TF_CT_COLORREF : TF_CT_NONE;
    attr->crBk.cr = kind_ == 1 ? RGB(255, 214, 102) : 0;
    attr->lsStyle = TF_LS_SOLID;
    attr->fBoldLine = kind_ == 1 ? TRUE : FALSE;
    attr->crLine.type = TF_CT_NONE;
    attr->bAttr = kind_ == 1 ? TF_ATTR_TARGET_CONVERTED : TF_ATTR_INPUT;
    return S_OK;
  }
  STDMETHODIMP SetAttributeInfo(const TF_DISPLAYATTRIBUTE*) override { return E_NOTIMPL; }
  STDMETHODIMP Reset() override { return S_OK; }

 private:
  LONG refCount_ = 1;
  int kind_ = 0;
};

class DisplayAttributeEnumerator : public IEnumTfDisplayAttributeInfo {
 public:
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_INVALIDARG;
    if (riid == IID_IUnknown || riid == IID_IEnumTfDisplayAttributeInfo) {
      *ppv = static_cast<IEnumTfDisplayAttributeInfo*>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refCount_); }
  STDMETHODIMP_(ULONG) Release() override {
    const ULONG count = InterlockedDecrement(&refCount_);
    if (count == 0) delete this;
    return count;
  }
  STDMETHODIMP Clone(IEnumTfDisplayAttributeInfo** enumInfo) override {
    if (!enumInfo) return E_INVALIDARG;
    auto* copy = new DisplayAttributeEnumerator();
    copy->index_ = index_;
    *enumInfo = copy;
    return S_OK;
  }
  STDMETHODIMP Next(ULONG count, ITfDisplayAttributeInfo** info, ULONG* fetched) override {
    if (!info) return E_INVALIDARG;
    ULONG got = 0;
    while (got < count && index_ < 2) {
      info[got] = new DisplayAttributeInfo(static_cast<int>(index_));
      index_ += 1;
      got += 1;
    }
    if (fetched) *fetched = got;
    return got == count ? S_OK : S_FALSE;
  }
  STDMETHODIMP Reset() override {
    index_ = 0;
    return S_OK;
  }
  STDMETHODIMP Skip(ULONG count) override {
    index_ += count;
    return index_ <= 2 ? S_OK : S_FALSE;
  }

 private:
  LONG refCount_ = 1;
  ULONG index_ = 0;
};

std::string ReadClipboardUtf8() {
  if (!OpenClipboard(nullptr)) return {};
  std::string text;
  if (HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
    if (const wchar_t* wide = static_cast<const wchar_t*>(GlobalLock(data))) {
      text = WideToUtf8(wide);
      GlobalUnlock(data);
    }
  }
  CloseClipboard();
  return text;
}

constexpr UINT kSymbolPadKeyMessage = WM_APP + 41;

bool DeferSymbolPadKey(DWORD vk, bool keyDown, bool keyUp) {
  if (!g_activeService) return false;
  const bool already = g_activeService->SymbolPadSwallowing(vk);
  if (!g_activeService->ArmSymbolPadKey(vk, keyDown, keyUp)) return false;
  // Inserting from inside the hook can fail the TSF edit session. Hide the key
  // from Word now, then choose the symbol after the hook returns.
  if (keyDown && !already) {
    const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    const LPARAM packed = (ctrl ? 1 : 0) | (alt ? 2 : 0);
    HWND hwnd = g_activeService->SymbolPadHwnd();
    if (!hwnd || !PostMessageW(hwnd, kSymbolPadKeyMessage, vk, packed)) {
      g_activeService->ApplySymbolPadKey(vk, ctrl, alt);
    }
  }
  return true;
}

LRESULT CALLBACK KeyboardHook(int code, WPARAM wParam, LPARAM lParam) {
  if (code == HC_ACTION && g_activeService) {
    const bool keyUp = (lParam & 0x80000000) != 0;
    if (wParam == VK_SHIFT || wParam == VK_LSHIFT || wParam == VK_RSHIFT) {
      // The low-level hook usually sees Shift first. Some hosts, including
      // Excel and Word, never finish that toggle, so the queued key is still
      // handled. OnShiftKey drops the duplicate release.
      g_activeService->OnShiftKey(keyUp, wParam);
    } else if (!keyUp) {
      g_activeService->NoteKeyDuringShift();
      const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
      const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
      const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
      if (wParam == VK_OEM_COMMA && ctrl && alt && !shift) g_activeService->ToggleSymbolTable();
    }
    // Word still inserts the raw key after the TSF sink eats it. Returning
    // nonzero here keeps that key out of the document.
    if (DeferSymbolPadKey(static_cast<DWORD>(wParam), !keyUp, keyUp)) return 1;
  }
  return CallNextHookEx(nullptr, code, wParam, lParam);
}

bool SettingsHotkeyWindow() {
  HWND hwnd = GetForegroundWindow();
  if (!hwnd) return false;
  wchar_t title[32] = {};
  GetWindowTextW(hwnd, title, 32);
  return wcscmp(title, L"小花輸入法設定") == 0;
}

LRESULT CALLBACK LowLevelKeyboardHook(int code, WPARAM wParam, LPARAM lParam) {
  if (code == HC_ACTION && g_activeService) {
    const auto* info = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
    DWORD processId = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &processId);
    if (info && processId == GetCurrentProcessId()) {
      const bool keyUp = wParam == WM_KEYUP || wParam == WM_SYSKEYUP;
      const bool keyDown = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
      if (info->vkCode == VK_SHIFT || info->vkCode == VK_LSHIFT || info->vkCode == VK_RSHIFT) {
        if (keyDown || keyUp) g_activeService->OnShiftKey(keyUp, info->vkCode, true);
      } else if (keyDown) {
        g_activeService->NoteKeyDuringShift();
      }
      // Windows keeps Ctrl+Space and Shift+Space as IME hotkeys, so those
      // key-downs never reach the text service. Handle the configured chord here.
      // The settings window still needs the key so a new chord can be recorded.
      if ((keyDown || keyUp) && info->vkCode == VK_SPACE && g_activeService->HandleSpaceHotkey(keyDown, keyUp) &&
          !SettingsHotkeyWindow()) {
        return 1;
      }
      // Word can insert the raw key even after the TSF sink eats it. Swallow the
      // punctuation-pad key here so Word never sees "?" and then a second Zhuyin.
      if ((keyDown || keyUp) && DeferSymbolPadKey(info->vkCode, keyDown, keyUp)) return 1;
    }
  }
  return CallNextHookEx(nullptr, code, wParam, lParam);
}

bool CompartmentEnabled(IUnknown* owner, REFGUID compartmentGuid) {
  if (!owner) return false;
  ITfCompartmentMgr* manager = nullptr;
  if (FAILED(owner->QueryInterface(IID_ITfCompartmentMgr, reinterpret_cast<void**>(&manager))) || !manager) {
    return false;
  }
  bool enabled = false;
  ITfCompartment* compartment = nullptr;
  if (SUCCEEDED(manager->GetCompartment(compartmentGuid, &compartment)) && compartment) {
    VARIANT value;
    VariantInit(&value);
    if (SUCCEEDED(compartment->GetValue(&value))) {
      if (value.vt == VT_I4) enabled = value.lVal != 0;
      else if (value.vt == VT_UI4) enabled = value.ulVal != 0;
      else if (value.vt == VT_BOOL) enabled = value.boolVal != VARIANT_FALSE;
    }
    VariantClear(&value);
    compartment->Release();
  }
  manager->Release();
  return enabled;
}

bool IsPasswordScope(InputScope scope) {
  switch (scope) {
    case IS_PASSWORD:
    case IS_NUMERIC_PASSWORD:
    case IS_NUMERIC_PIN:
    case IS_ALPHANUMERIC_PIN:
    case IS_ALPHANUMERIC_PIN_SET:
      return true;
    default:
      return false;
  }
}

bool ReadInputScopePasswordFromRange(ITfReadOnlyProperty* property, TfEditCookie cookie, ITfRange* range) {
  if (!property || !range) return false;
  VARIANT value;
  VariantInit(&value);
  bool password = false;
  if (SUCCEEDED(property->GetValue(cookie, range, &value)) && value.vt == VT_UNKNOWN && value.punkVal) {
    ITfInputScope* inputScope = nullptr;
    if (SUCCEEDED(value.punkVal->QueryInterface(IID_ITfInputScope, reinterpret_cast<void**>(&inputScope))) &&
        inputScope) {
      InputScope* scopes = nullptr;
      UINT count = 0;
      if (SUCCEEDED(inputScope->GetInputScopes(&scopes, &count)) && scopes) {
        for (UINT i = 0; i < count; ++i) {
          if (IsPasswordScope(scopes[i])) {
            password = true;
            break;
          }
        }
        CoTaskMemFree(scopes);
      }
      inputScope->Release();
    }
  }
  VariantClear(&value);
  return password;
}

constexpr GUID kInputScopeProperty = {
    0x1713dd5a, 0x68e7, 0x4a5b, {0x9a, 0xf6, 0x59, 0x2a, 0x59, 0x5c, 0x77, 0x8d}};

bool ReadInputScopePassword(ITfContext* context, TfEditCookie cookie) {
  if (!context) return false;
  ITfReadOnlyProperty* properties[2] = {nullptr, nullptr};
  ITfProperty* contextProperty = nullptr;
  if (SUCCEEDED(context->GetProperty(kInputScopeProperty, &contextProperty)) && contextProperty) {
    contextProperty->QueryInterface(IID_ITfReadOnlyProperty, reinterpret_cast<void**>(&properties[0]));
    contextProperty->Release();
  }
  context->GetAppProperty(kInputScopeProperty, &properties[1]);
  if (!properties[0] && !properties[1]) return false;

  ITfRange* ranges[2] = {nullptr, nullptr};
  TF_SELECTION selection{};
  ULONG fetched = 0;
  if (SUCCEEDED(context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1, &selection, &fetched)) && fetched > 0 &&
      selection.range) {
    ranges[0] = selection.range;
  }
  ITfRange* start = nullptr;
  if (SUCCEEDED(context->GetStart(cookie, &start)) && start) ranges[1] = start;

  bool password = false;
  for (ITfReadOnlyProperty* property : properties) {
    for (ITfRange* range : ranges) {
      if (!password && property && range) password = ReadInputScopePasswordFromRange(property, cookie, range);
    }
  }
  for (ITfRange* range : ranges) {
    if (range) range->Release();
  }
  for (ITfReadOnlyProperty* property : properties) {
    if (property) property->Release();
  }
  return password;
}

class InputScopePasswordSession : public ITfEditSession {
 public:
  explicit InputScopePasswordSession(ITfContext* context) : context_(context) {
    if (context_) context_->AddRef();
  }
  ~InputScopePasswordSession() {
    if (context_) context_->Release();
  }
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_INVALIDARG;
    if (riid == IID_IUnknown || riid == IID_ITfEditSession) {
      *ppv = static_cast<ITfEditSession*>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refCount_); }
  STDMETHODIMP_(ULONG) Release() override {
    const ULONG count = InterlockedDecrement(&refCount_);
    if (count == 0) delete this;
    return count;
  }
  STDMETHODIMP DoEditSession(TfEditCookie cookie) override {
    password_ = ReadInputScopePassword(context_, cookie);
    return S_OK;
  }
  bool password() const { return password_; }

 private:
  LONG refCount_ = 1;
  ITfContext* context_;
  bool password_ = false;
};

bool IsPasswordEditWindow() {
  GUITHREADINFO info{};
  info.cbSize = sizeof(info);
  HWND hwnd = nullptr;
  if (GetGUIThreadInfo(GetCurrentThreadId(), &info)) hwnd = info.hwndFocus;
  if (!hwnd) hwnd = GetFocus();
  if (!hwnd) return false;
  wchar_t className[128] = {};
  if (!GetClassNameW(hwnd, className, 128)) return false;
  if (_wcsicmp(className, L"Edit") != 0 && _wcsicmp(className, L"TEdit") != 0 &&
      _wcsnicmp(className, L"WindowsForms10.EDIT", 19) != 0 &&
      _wcsnicmp(className, L"RichEdit", 8) != 0 && _wcsnicmp(className, L"RICHEDIT", 8) != 0) {
    return false;
  }
  const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
  if (style & ES_PASSWORD) return true;
  if (_wcsnicmp(className, L"RichEdit", 8) != 0 && _wcsnicmp(className, L"RICHEDIT", 8) != 0) return false;
  DWORD_PTR passwordChar = 0;
  if (SendMessageTimeoutW(hwnd, EM_GETPASSWORDCHAR, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 30, &passwordChar) &&
      passwordChar != 0) {
    return true;
  }
  return false;
}

std::string VkToKey(UINT vk, bool shift) {
  if (vk >= 'A' && vk <= 'Z') {
    char ch = static_cast<char>(vk);
    if (!shift) ch = static_cast<char>(ch - 'A' + 'a');
    return std::string(1, ch);
  }
  if (vk >= '0' && vk <= '9') {
    if (!shift) return std::string(1, static_cast<char>(vk));
    constexpr char kShiftDigits[] = ")!@#$%^&*(";
    return std::string(1, kShiftDigits[vk - '0']);
  }
  if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return std::string(1, static_cast<char>('0' + (vk - VK_NUMPAD0)));
  switch (vk) {
    case VK_DECIMAL: return ".";
    case VK_MULTIPLY: return "*";
    case VK_ADD: return "+";
    case VK_SUBTRACT: return "-";
    case VK_DIVIDE: return "/";
    case VK_OEM_MINUS: return shift ? "_" : "-";
    case VK_OEM_PLUS: return shift ? "+" : "=";
    case VK_OEM_1: return shift ? ":" : ";";
    case VK_OEM_COMMA: return shift ? "<" : ",";
    case VK_OEM_PERIOD: return shift ? ">" : ".";
    case VK_OEM_2: return shift ? "?" : "/";
    case VK_OEM_3: return shift ? "~" : "`";
    case VK_OEM_4: return shift ? "{" : "[";
    case VK_OEM_6: return shift ? "}" : "]";
    case VK_OEM_5: return shift ? "|" : "\\";
    case VK_OEM_7: return shift ? "\"" : "'";
    case VK_SPACE: return " ";
    case VK_BACK: return "Backspace";
    case VK_DELETE: return "Delete";
    case VK_RETURN: return "Enter";
    case VK_ESCAPE: return "Escape";
    case VK_INSERT: return "Insert";
    case VK_DOWN: return "ArrowDown";
    case VK_UP: return "ArrowUp";
    case VK_LEFT: return "ArrowLeft";
    case VK_RIGHT: return "ArrowRight";
    case VK_NEXT: return "PageDown";
    case VK_PRIOR: return "PageUp";
    case VK_HOME: return "Home";
    case VK_END: return "End";
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT: return "Shift";
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL: return "Control";
    default: return {};
  }
}

}  // namespace

Dictionary* SharedDictionary() {
  std::lock_guard<std::mutex> lock(g_dictMutex);
  if (!g_dictionaryTried) {
    g_dictionaryTried = true;
    g_dictionaryOk = g_dictionary.Load(DictPath());
  }
  return g_dictionaryOk ? &g_dictionary : nullptr;
}

TextService::TextService() { DllAddRef(); }

TextService::~TextService() {
  Deactivate();
  DllRelease();
}

STDMETHODIMP TextService::QueryInterface(REFIID riid, void** ppv) {
  if (!ppv) return E_INVALIDARG;
  if (riid == IID_IUnknown || riid == IID_ITfTextInputProcessor) {
    *ppv = static_cast<ITfTextInputProcessor*>(this);
  } else if (riid == IID_ITfTextInputProcessorEx) {
    *ppv = static_cast<ITfTextInputProcessorEx*>(this);
  } else if (riid == IID_ITfThreadMgrEventSink) {
    *ppv = static_cast<ITfThreadMgrEventSink*>(this);
  } else if (riid == IID_ITfKeyEventSink) {
    *ppv = static_cast<ITfKeyEventSink*>(this);
  } else if (riid == IID_ITfCompositionSink) {
    *ppv = static_cast<ITfCompositionSink*>(this);
  } else if (riid == IID_ITfDisplayAttributeProvider) {
    *ppv = static_cast<ITfDisplayAttributeProvider*>(this);
  } else {
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  AddRef();
  return S_OK;
}

STDMETHODIMP_(ULONG) TextService::AddRef() { return InterlockedIncrement(&refCount_); }

STDMETHODIMP_(ULONG) TextService::Release() {
  const ULONG count = InterlockedDecrement(&refCount_);
  if (count == 0) delete this;
  return count;
}

STDMETHODIMP TextService::Activate(ITfThreadMgr* threadMgr, TfClientId clientId) {
  Dictionary* dict = SharedDictionary();
  if (!dict) return E_FAIL;
  threadMgr_ = threadMgr;
  threadMgr_->AddRef();
  clientId_ = clientId;
  composer_ = new Composer(dict);
  candidates_ = new CandidateWindow(this);
  symbols_ = new SymbolWindow(this);
  if (!InitThreadSink() || !InitKeySink()) {
    Deactivate();
    return E_FAIL;
  }
  InitLangBar();
  SyncConversionMode();
  ITfCategoryMgr* categories = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr,
                                 reinterpret_cast<void**>(&categories))) &&
      categories) {
    categories->RegisterGUID(GUID_HsiaoHuaDisplayAttribute, &displayAtom_);
    categories->RegisterGUID(GUID_HsiaoHuaSelectedAttribute, &selectedAtom_);
    categories->Release();
  }
  g_activeService = this;
  keyboardHook_ = SetWindowsHookExW(WH_KEYBOARD, KeyboardHook, nullptr, GetCurrentThreadId());
  lowLevelHook_ = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardHook, ModuleInstance(), 0);
  ITfDocumentMgr* docMgr = nullptr;
  if (SUCCEEDED(threadMgr_->GetFocus(&docMgr)) && docMgr) {
    SetFocusContext(docMgr);
    docMgr->Release();
  }
  return S_OK;
}

STDMETHODIMP TextService::ActivateEx(ITfThreadMgr* threadMgr, TfClientId clientId, DWORD) {
  return Activate(threadMgr, clientId);
}

STDMETHODIMP TextService::Deactivate() {
  if (keyboardHook_) {
    UnhookWindowsHookEx(keyboardHook_);
    keyboardHook_ = nullptr;
  }
  if (lowLevelHook_) {
    UnhookWindowsHookEx(lowLevelHook_);
    lowLevelHook_ = nullptr;
  }
  if (g_activeService == this) g_activeService = nullptr;
  if (candidates_) {
    candidates_->Hide();
    delete candidates_;
    candidates_ = nullptr;
  }

  if (symbols_) {
    symbols_->Hide();
    delete symbols_;
    symbols_ = nullptr;
  }
  swallowVk_ = 0;
  HideModeToast();
  if (composition_) {
    composition_->Release();
    composition_ = nullptr;
  }
  UninitLangBar();
  UninitKeySink();
  UninitThreadSink();
  if (focusContext_) {
    focusContext_->Release();
    focusContext_ = nullptr;
  }
  if (threadMgr_) {
    threadMgr_->Release();
    threadMgr_ = nullptr;
  }
  delete composer_;
  composer_ = nullptr;
  clientId_ = TF_CLIENTID_NULL;
  return S_OK;
}

bool TextService::InitKeySink() {
  ITfKeystrokeMgr* keystroke = nullptr;
  if (FAILED(threadMgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke))) || !keystroke) {
    return false;
  }
  const HRESULT hr = keystroke->AdviseKeyEventSink(clientId_, static_cast<ITfKeyEventSink*>(this), TRUE);
  keystroke->Release();
  return SUCCEEDED(hr);
}

bool TextService::InitLangBar() {
  ITfLangBarItemMgr* langBarMgr = nullptr;
  if (FAILED(threadMgr_->QueryInterface(IID_ITfLangBarItemMgr, reinterpret_cast<void**>(&langBarMgr))) || !langBarMgr) {
    return false;
  }
  langBar_ = new LangBarButton(this);
  const HRESULT hr = langBarMgr->AddItem(langBar_);
  langBarMgr->Release();
  if (FAILED(hr)) {
    langBar_->Release();
    langBar_ = nullptr;
    return false;
  }
  return true;
}

void TextService::UninitLangBar() {
  if (!langBar_) return;
  if (threadMgr_) {
    ITfLangBarItemMgr* langBarMgr = nullptr;
    if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfLangBarItemMgr, reinterpret_cast<void**>(&langBarMgr))) && langBarMgr) {
      langBarMgr->RemoveItem(langBar_);
      langBarMgr->Release();
    }
  }
  langBar_->Release();
  langBar_ = nullptr;
}

void TextService::RefreshLangBar() {
  if (langBar_) langBar_->Refresh();
}

void TextService::SyncConversionMode() {
  if (!threadMgr_ || clientId_ == TF_CLIENTID_NULL) return;
  ITfCompartmentMgr* compartments = nullptr;
  if (FAILED(threadMgr_->QueryInterface(IID_ITfCompartmentMgr, reinterpret_cast<void**>(&compartments))) ||
      !compartments) {
    return;
  }
  ITfCompartment* compartment = nullptr;
  if (SUCCEEDED(compartments->GetCompartment(GUID_COMPARTMENT_KEYBOARD_INPUTMODE_CONVERSION, &compartment)) &&
      compartment) {
    VARIANT value;
    VariantInit(&value);
    value.vt = VT_I4;
    const bool englishIdle = IsEnglishMode() && !(composer_ && composer_->State().composing);
    value.lVal = englishIdle ? 0 : TF_CONVERSIONMODE_NATIVE;
    compartment->SetValue(clientId_, &value);
    compartment->Release();
  }
  compartments->Release();
}

void TextService::UninitKeySink() {
  if (!threadMgr_ || clientId_ == TF_CLIENTID_NULL) return;
  ITfKeystrokeMgr* keystroke = nullptr;
  if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke))) && keystroke) {
    keystroke->UnadviseKeyEventSink(clientId_);
    keystroke->Release();
  }
}

bool TextService::InitThreadSink() {
  ITfSource* source = nullptr;
  if (FAILED(threadMgr_->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&source))) || !source) return false;
  const HRESULT hr =
      source->AdviseSink(IID_ITfThreadMgrEventSink, static_cast<ITfThreadMgrEventSink*>(this), &threadSinkCookie_);
  source->Release();
  return SUCCEEDED(hr);
}

void TextService::UninitThreadSink() {
  if (!threadMgr_ || threadSinkCookie_ == TF_INVALID_COOKIE) return;
  ITfSource* source = nullptr;
  if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&source))) && source) {
    source->UnadviseSink(threadSinkCookie_);
    source->Release();
  }
  threadSinkCookie_ = TF_INVALID_COOKIE;
}

void TextService::SetFocusContext(ITfDocumentMgr* docMgr) {
  if (focusContext_) {
    focusContext_->Release();
    focusContext_ = nullptr;
  }
  if (docMgr) docMgr->GetTop(&focusContext_);
}

void TextService::EnsureFocusContext() {
  if (focusContext_ || !threadMgr_) return;
  ITfDocumentMgr* docMgr = nullptr;
  if (SUCCEEDED(threadMgr_->GetFocus(&docMgr)) && docMgr) {
    SetFocusContext(docMgr);
    docMgr->Release();
  }
}

bool TextService::IsKeyboardDisabled() const {
  if (threadMgr_ && CompartmentEnabled(threadMgr_, GUID_COMPARTMENT_KEYBOARD_DISABLED)) return true;
  if (focusContext_ && CompartmentEnabled(focusContext_, GUID_COMPARTMENT_KEYBOARD_DISABLED)) return true;
  return false;
}

bool TextService::IsPasswordInput(ITfContext* context) {
  if (!context) context = focusContext_;
  if (!context) {
    passwordInput_ = false;
    return false;
  }
  if (IsPasswordEditWindow() || CompartmentEnabled(context, GUID_COMPARTMENT_KEYBOARD_DISABLED) ||
      (threadMgr_ && CompartmentEnabled(threadMgr_, GUID_COMPARTMENT_KEYBOARD_DISABLED))) {
    passwordInput_ = true;
    return true;
  }
  bool password = false;
  if (clientId_ != TF_CLIENTID_NULL) {
    auto* session = new InputScopePasswordSession(context);
    HRESULT sessionResult = S_OK;
    HRESULT hr = context->RequestEditSession(clientId_, session, TF_ES_SYNC | TF_ES_READ, &sessionResult);
    password = SUCCEEDED(hr) && SUCCEEDED(sessionResult) && session->password();
    session->Release();
  }
  passwordInput_ = password;
  return password;
}

STDMETHODIMP TextService::OnInitDocumentMgr(ITfDocumentMgr*) { return S_OK; }
STDMETHODIMP TextService::OnUninitDocumentMgr(ITfDocumentMgr*) { return S_OK; }
STDMETHODIMP TextService::OnSetFocus(ITfDocumentMgr* focus, ITfDocumentMgr*) {
  swallowVk_ = 0;
  SetFocusContext(focus);
  IsPasswordInput(focusContext_);
  return S_OK;
}
STDMETHODIMP TextService::OnPushContext(ITfContext*) { return S_OK; }
STDMETHODIMP TextService::OnPopContext(ITfContext*) { return S_OK; }
STDMETHODIMP TextService::OnSetFocus(BOOL) { return S_OK; }
STDMETHODIMP TextService::OnPreservedKey(ITfContext*, REFGUID, BOOL* eaten) {
  if (eaten) *eaten = FALSE;
  return S_OK;
}

KeyEvent TextService::TranslateKey(WPARAM wParam, LPARAM) const {
  KeyEvent event;
  event.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  event.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  event.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
  event.meta = (GetKeyState(VK_LWIN) & 0x8000) != 0 || (GetKeyState(VK_RWIN) & 0x8000) != 0;
  event.key = VkToKey(static_cast<UINT>(wParam), event.shift);
  event.literal = (wParam >= VK_NUMPAD0 && wParam <= VK_NUMPAD9) || wParam == VK_DECIMAL || wParam == VK_MULTIPLY ||
                  wParam == VK_ADD || wParam == VK_SUBTRACT || wParam == VK_DIVIDE;
  return event;
}

bool TextService::HandleKey(ITfContext* context, WPARAM wParam, LPARAM lParam, bool keyUp, bool apply) {
  if (!composer_) return false;
  // Password and PIN fields must receive plain ASCII from the host. Let every
  // key pass through instead of starting or updating a composition.
  if (!keyUp && IsPasswordInput(context)) {
    swallowVk_ = 0;
    return false;
  }
  // A win10 symbol key closes the pad on the first key-down. The same physical
  // press can still arrive again as auto-repeat, or after Shift is released, and
  // would then be typed as Zhuyin. Hold that virtual key until its key-up.
  if (swallowVk_ != 0 && static_cast<UINT>(wParam) == swallowVk_) {
    // Some hosts only deliver the test key-up. Clear here so the next press of
    // the same key can type again.
    if (keyUp) swallowVk_ = 0;
    return true;
  }
  const KeyEvent event = TranslateKey(wParam, lParam);
  if (event.key.empty()) return false;
  if (keyUp) {
    if (event.key != "Control" || !composer_) return false;
    if (apply) RequestApply(context, composer_->HandleKeyUp(event));
    return false;
  }
  if (event.key == "Control") {
    if (apply && composer_) composer_->HandleKey(event);
    return false;
  }
  const bool symbolHotkey = event.ctrl && event.alt && !event.shift && !event.meta && event.key == ",";
  if (symbolHotkey) {
    if (apply) ToggleSymbolTable();
    return true;
  }
  if (symbols_ && symbols_->IsOpen() && symbols_->Table() == "win10") {
    const std::string base = VkToKey(static_cast<UINT>(wParam), false);
    if (!apply) return symbols_->HandleKey(base, event.shift, event.ctrl, event.alt);
    // Set this before inserting. The edit session can deliver the same key again
    // before this call returns, and the pad is already closed by then.
    if (!event.ctrl && !event.alt && (symbols_->Win10Chooses(base) || base == "Escape")) {
      swallowVk_ = static_cast<UINT>(wParam);
    }
    symbols_->HandleKey(base, event.shift, event.ctrl, event.alt);
    return true;
  }
  if (symbols_ && symbols_->IsOpen() && event.key == "Escape") {
    if (apply) symbols_->Hide();
    return true;
  }
  const bool paste = composer_->State().composing &&
                     ((event.ctrl && !event.shift && !event.alt && !event.meta && event.key == "v") ||
                      (event.shift && !event.ctrl && !event.alt && !event.meta && event.key == "Insert"));
  if (paste) {
    if (!apply) return true;
    const std::string text = ReadClipboardUtf8();
    if (!text.empty()) RequestApply(context, composer_->InsertPaste(text));
    return true;
  }
  if (!composer_->Consumes(event)) return false;
  if (!apply) return true;
  const bool wasFullWidth = composer_->FullWidth();
  const ComposerState state = composer_->HandleKey(event);
  if (composer_->FullWidth() != wasFullWidth) {
    RefreshLangBar();
    ShowModeToast(composer_->FullWidth() ? L"全形" : L"半形");
  }
  RequestApply(context, state);
  return true;
}

STDMETHODIMP TextService::OnTestKeyDown(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) {
  if (!eaten) return E_INVALIDARG;
  if (wParam == VK_SHIFT || wParam == VK_LSHIFT || wParam == VK_RSHIFT) {
    OnShiftKey(false, wParam);
    *eaten = FALSE;
    return S_OK;
  }
  if (shiftDown_ || (GetKeyState(VK_SHIFT) & 0x8000) != 0) otherKeyDuringShift_ = true;
  *eaten = HandleKey(context, wParam, lParam, false, false) ? TRUE : FALSE;
  return S_OK;
}

STDMETHODIMP TextService::OnKeyDown(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) {
  if (!eaten) return E_INVALIDARG;
  if (wParam != VK_SHIFT && wParam != VK_LSHIFT && wParam != VK_RSHIFT) NoteKeyDuringShift();
  *eaten = HandleKey(context, wParam, lParam, false, true) ? TRUE : FALSE;
  return S_OK;
}

STDMETHODIMP TextService::OnTestKeyUp(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) {
  if (!eaten) return E_INVALIDARG;
  if (wParam == VK_SHIFT || wParam == VK_LSHIFT || wParam == VK_RSHIFT) {
    // Excel, Word, and similar hosts can miss the low-level Shift toggle.
    // The TSF key-up still arrives, and a duplicate release is ignored.
    OnShiftKey(true, wParam);
  }
  *eaten = HandleKey(context, wParam, lParam, true, false) ? TRUE : FALSE;
  return S_OK;
}

STDMETHODIMP TextService::OnKeyUp(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) {
  if (!eaten) return E_INVALIDARG;
  *eaten = HandleKey(context, wParam, lParam, true, true) ? TRUE : FALSE;
  return S_OK;
}

void TextService::NoteKeyDuringShift() {
  if (shiftDown_) otherKeyDuringShift_ = true;
}

bool TextService::IsEnglishMode() const { return composer_ && composer_->Mode() == "en"; }

bool TextService::IsFullWidth() const { return composer_ && composer_->FullWidth(); }

void TextService::ToggleInputMode() {
  if (!composer_) return;
  EnsureFocusContext();
  composer_->ToggleMode();
  if (focusContext_) RequestApply(focusContext_, composer_->State());
  SyncConversionMode();
  RefreshLangBar();
}

void TextService::ToggleShiftTap() {
  if (!composer_) return;
  EnsureFocusContext();
  SharedDictionary()->ReloadUserData();
  if (SharedDictionary()->Settings().hotkeys.toggleMode != "Shift") return;
  // Use the cached focus state here: this runs inside the low-level keyboard
  // hook, where a synchronous TSF edit session can time out in some hosts.
  if (passwordInput_) return;
  ToggleInputMode();
}

bool TextService::HandleSpaceHotkey(bool keyDown, bool keyUp) {
  if (keyUp) {
    if (!spaceHotkeyDown_) return false;
    spaceHotkeyDown_ = false;
    return true;
  }
  if (!keyDown || !composer_) return false;
  if (spaceHotkeyDown_) return true;
  const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0 || shiftDown_;
  const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
  if (alt || (!ctrl && !shift)) return false;
  // Low-level hooks must stay fast. Use the cached password-field state
  // instead of opening a synchronous TSF edit session inside the hook.
  if (passwordInput_) return false;
  if (Dictionary* dict = SharedDictionary()) dict->ReloadUserData();
  KeyEvent event;
  event.key = "Space";
  event.ctrl = ctrl;
  event.shift = shift;
  event.alt = alt;
  if (!composer_->Consumes(event)) return false;
  spaceHotkeyDown_ = true;
  EnsureFocusContext();
  const bool wasFullWidth = composer_->FullWidth();
  const ComposerState state = composer_->HandleKey(event);
  if (composer_->FullWidth() != wasFullWidth) {
    RefreshLangBar();
    ShowModeToast(composer_->FullWidth() ? L"全形" : L"半形");
  }
  if (focusContext_) RequestApply(focusContext_, state);
  SyncConversionMode();
  RefreshLangBar();
  return true;
}

void TextService::OnShiftKey(bool keyUp, WPARAM vk, bool lowLevel) {
  // Shift is not eaten, so the low-level hook, the thread hook, and the TSF key
  // sink can all see the same press. Handle each physical tap once. A key-up
  // with no matching key-down is still a tap: search hosts sometimes drop the
  // key-down. Do not invent a new key-down for that key-up, or the same tap
  // toggles twice and the mode stays put.
  if (!keyUp) {
    if (!lowLevel) {
      // The low-level hook can finish the tap before this queued key-down runs.
      // By then Shift is already up, so this is the same press, not a new one.
      const bool held = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0 ||
                        (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0 ||
                        (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0;
      if (!held) return;
    }
    if (!shiftDown_) {
      shiftDown_ = true;
      otherKeyDuringShift_ = false;
    }
    return;
  }
  const bool otherShiftHeld = (vk == VK_LSHIFT && (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0) ||
                              (vk == VK_RSHIFT && (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0);
  if (otherShiftHeld) return;
  const DWORD now = GetTickCount();
  if (!shiftDown_) {
    if (lastShiftRelease_ != 0 && now - lastShiftRelease_ < 300) return;
    lastShiftRelease_ = now;
    ToggleShiftTap();
    return;
  }
  const bool chorded = otherKeyDuringShift_;
  shiftDown_ = false;
  otherKeyDuringShift_ = false;
  lastShiftRelease_ = now;
  if (chorded || !composer_) return;
  ToggleShiftTap();
}

bool TextService::EatSymbolPadKey(DWORD vk, bool keyDown, bool keyUp) {
  if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_CONTROL || vk == VK_LCONTROL ||
      vk == VK_RCONTROL || vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU) {
    return false;
  }
  if (swallowVk_ != 0 && vk == swallowVk_) {
    if (keyUp) swallowVk_ = 0;
    return true;
  }
  if (!keyDown || !symbols_ || !symbols_->IsOpen() || symbols_->Table() != "win10") return false;
  const std::string base = VkToKey(static_cast<UINT>(vk), false);
  if (base.empty()) return false;
  const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
  if (!ctrl && !alt && (symbols_->Win10Chooses(base) || base == "Escape")) swallowVk_ = static_cast<UINT>(vk);
  symbols_->HandleKey(base, false, ctrl, alt);
  return true;
}

bool TextService::ArmSymbolPadKey(DWORD vk, bool keyDown, bool keyUp) {
  if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_CONTROL || vk == VK_LCONTROL ||
      vk == VK_RCONTROL || vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU) {
    return false;
  }
  const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
  // Ctrl+Alt+, opens the pad. Do not treat that comma as a symbol choice.
  if (vk == VK_OEM_COMMA && ctrl && alt) return false;
  if (swallowVk_ != 0 && vk == swallowVk_) {
    if (keyUp) swallowVk_ = 0;
    return true;
  }
  if (!keyDown || !symbols_ || !symbols_->IsOpen() || symbols_->Table() != "win10") return false;
  const std::string base = VkToKey(static_cast<UINT>(vk), false);
  if (base.empty()) return false;
  swallowVk_ = static_cast<UINT>(vk);
  return true;
}

void TextService::ApplySymbolPadKey(DWORD vk, bool ctrl, bool alt) {
  if (!symbols_ || !symbols_->IsOpen() || symbols_->Table() != "win10") return;
  const std::string base = VkToKey(static_cast<UINT>(vk), false);
  if (base.empty()) return;
  symbols_->HandleKey(base, false, ctrl, alt);
}

void TextService::ToggleSymbolTable() {
  if (!symbols_ || !composer_) return;
  EnsureFocusContext();
  if (IsPasswordInput(focusContext_)) return;
  const DWORD now = GetTickCount();
  if (now - lastSymbolToggle_ < 400) return;
  lastSymbolToggle_ = now;
  if (symbols_->IsOpen()) {
    symbols_->Hide();
    return;
  }
  if (Dictionary* dict = SharedDictionary()) dict->ReloadUserData();
  RECT anchor{};
  GUITHREADINFO gui{};
  gui.cbSize = sizeof(gui);
  if (GetGUIThreadInfo(GetCurrentThreadId(), &gui) && gui.hwndCaret) {
    POINT topLeft{gui.rcCaret.left, gui.rcCaret.top};
    POINT bottomRight{gui.rcCaret.right, gui.rcCaret.bottom};
    if (ClientToScreen(gui.hwndCaret, &topLeft) && ClientToScreen(gui.hwndCaret, &bottomRight)) {
      anchor = RECT{topLeft.x, topLeft.y, std::max(bottomRight.x, topLeft.x + 1), std::max(bottomRight.y, topLeft.y + 1)};
    }
  }
  if (anchor.right <= anchor.left || anchor.bottom <= anchor.top) {
    POINT cursor{};
    GetCursorPos(&cursor);
    anchor = RECT{cursor.x, cursor.y, cursor.x + 1, cursor.y + 16};
  }
  symbols_->Show(SharedDictionary() ? SharedDictionary()->Settings().symbolTable : "win10", anchor);
}

void TextService::InsertSymbol(const std::wstring& symbol) {
  EnsureFocusContext();
  if (!composer_ || !focusContext_ || symbol.empty()) return;
  if (IsPasswordInput(focusContext_)) {
    if (symbols_) symbols_->Hide();
    return;
  }
  const ComposerState& state = composer_->InsertSymbol(WideToUtf8(symbol));
  RequestApply(focusContext_, state);
}

void TextService::SendSymbolEdit(const std::string& action) {
  WORD vk = 0;
  if (action == "bs") vk = VK_BACK;
  else if (action == "del") vk = VK_DELETE;
  else if (action == "enter") vk = VK_RETURN;
  else if (action == "space") vk = VK_SPACE;
  else if (action == "left") vk = VK_LEFT;
  else if (action == "right") vk = VK_RIGHT;
  else if (action == "up") vk = VK_UP;
  else if (action == "down") vk = VK_DOWN;
  if (!vk) return;
  INPUT inputs[2]{};
  inputs[0].type = INPUT_KEYBOARD;
  inputs[0].ki.wVk = vk;
  inputs[1].type = INPUT_KEYBOARD;
  inputs[1].ki.wVk = vk;
  inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
  SendInput(2, inputs, sizeof(INPUT));
}

void TextService::ChooseCandidate(int index) {
  if (!composer_ || !focusContext_) return;
  composer_->ChooseCandidate(index);
  RequestApply(focusContext_, composer_->State());
}

void TextService::PageCandidates(int delta) {
  if (!composer_ || !focusContext_) return;
  composer_->MoveCandidatePage(delta);
  RequestApply(focusContext_, composer_->State());
}

void TextService::RequestApply(ITfContext* context, const ComposerState& state) {
  if (!context) return;
  auto* session = new EditSession(this, context, state);
  HRESULT sessionResult = S_OK;
  HRESULT hr = context->RequestEditSession(clientId_, session, TF_ES_SYNC | TF_ES_READWRITE, &sessionResult);
  session->Release();
  // Word accepts the request but rejects a synchronous edit that does not come
  // from the key event itself. The same insert succeeds when it is queued.
  if (FAILED(hr) || FAILED(sessionResult)) {
    auto* asyncSession = new EditSession(this, context, state);
    HRESULT asyncResult = S_OK;
    context->RequestEditSession(clientId_, asyncSession, TF_ES_READWRITE | TF_ES_ASYNCDONTCARE, &asyncResult);
    asyncSession->Release();
  }
}

HRESULT TextService::ApplyState(TfEditCookie cookie, ITfContext* context, const ComposerState& state) {
  const std::wstring commit = Utf8ToWide(state.commit);
  const std::wstring composition = Utf8ToWide(state.composition);

  if (!commit.empty()) {
    if (composition_) {
      SetCompositionText(cookie, commit);
      FinishComposition(cookie, context);
    } else {
      InsertText(cookie, context, commit);
    }
  } else if (!state.composing && composition_) {
    SetCompositionText(cookie, L"");
    FinishComposition(cookie, context);
  }

  if (state.composing) {
    EnsureComposition(cookie, context);
    SetCompositionText(cookie, composition);
    ApplyDisplayAttribute(cookie, context, state);
    SetCompositionCaret(cookie, context, Utf16Offset(state.composition, state.caret));
  }

  if (candidates_) {
    if (state.candidatesOpen) candidates_->Show(state, CompositionRect(cookie, context));
    else candidates_->Hide();
  }
  return S_OK;
}

void TextService::EnsureComposition(TfEditCookie cookie, ITfContext* context) {
  if (composition_) return;
  ITfInsertAtSelection* insert = nullptr;
  ITfContextComposition* contextComposition = nullptr;
  ITfRange* range = nullptr;
  if (FAILED(context->QueryInterface(IID_ITfInsertAtSelection, reinterpret_cast<void**>(&insert))) || !insert) return;
  insert->InsertTextAtSelection(cookie, TF_IAS_QUERYONLY, nullptr, 0, &range);
  insert->Release();
  if (!range) return;
  if (SUCCEEDED(context->QueryInterface(IID_ITfContextComposition, reinterpret_cast<void**>(&contextComposition))) &&
      contextComposition) {
    contextComposition->StartComposition(cookie, range, static_cast<ITfCompositionSink*>(this), &composition_);
    contextComposition->Release();
  }
  range->Release();
}

void TextService::SetCompositionText(TfEditCookie cookie, const std::wstring& text) {
  if (!composition_) return;
  ITfRange* range = nullptr;
  if (FAILED(composition_->GetRange(&range)) || !range) return;
  range->SetText(cookie, 0, text.c_str(), static_cast<LONG>(text.size()));
  range->Release();
}

void TextService::EndComposition(TfEditCookie cookie) {
  if (!composition_) return;
  endingComposition_ = true;
  composition_->EndComposition(cookie);
  composition_->Release();
  composition_ = nullptr;
  endingComposition_ = false;
}

void TextService::SetSelectionToRangeEnd(TfEditCookie cookie, ITfContext* context, ITfRange* range) {
  if (!context || !range) return;
  ITfRange* caret = nullptr;
  if (FAILED(range->Clone(&caret)) || !caret) return;
  if (SUCCEEDED(caret->Collapse(cookie, TF_ANCHOR_END))) {
    TF_SELECTION selection {};
    selection.range = caret;
    selection.style.ase = TF_AE_END;
    selection.style.fInterimChar = FALSE;
    context->SetSelection(cookie, 1, &selection);
  }
  caret->Release();
}

void TextService::FinishComposition(TfEditCookie cookie, ITfContext* context) {
  ITfRange* range = nullptr;
  if (composition_ && SUCCEEDED(composition_->GetRange(&range)) && range) {
    SetSelectionToRangeEnd(cookie, context, range);
    range->Release();
  }
  EndComposition(cookie);
}

void TextService::InsertText(TfEditCookie cookie, ITfContext* context, const std::wstring& text) {
  ITfInsertAtSelection* insert = nullptr;
  if (FAILED(context->QueryInterface(IID_ITfInsertAtSelection, reinterpret_cast<void**>(&insert))) || !insert) return;
  ITfRange* range = nullptr;
  insert->InsertTextAtSelection(cookie, 0, text.c_str(), static_cast<LONG>(text.size()), &range);
  insert->Release();
  if (range) {
    SetSelectionToRangeEnd(cookie, context, range);
    range->Release();
  }
}

void TextService::ApplyDisplayAttribute(TfEditCookie cookie, ITfContext* context, const ComposerState& state) {
  if (!composition_ || displayAtom_ == TF_INVALID_GUIDATOM) return;
  ITfProperty* property = nullptr;
  ITfRange* range = nullptr;
  if (FAILED(context->GetProperty(GUID_PROP_ATTRIBUTE, &property)) || !property) return;
  if (SUCCEEDED(composition_->GetRange(&range)) && range) {
    VARIANT value;
    VariantInit(&value);
    value.vt = VT_I4;
    value.lVal = static_cast<LONG>(displayAtom_);
    property->SetValue(cookie, range, &value);
    if (state.candidatesOpen && selectedAtom_ != TF_INVALID_GUIDATOM && !state.targetText.empty()) {
      const std::wstring target = Utf8ToWide(state.targetText);
      ITfRange* selected = nullptr;
      if (SUCCEEDED(range->Clone(&selected)) && selected) {
        selected->Collapse(cookie, TF_ANCHOR_START);
        LONG moved = 0;
        const LONG start = Utf16Offset(state.composition, state.targetOffset);
        selected->ShiftEnd(cookie, start + static_cast<LONG>(target.size()), &moved, nullptr);
        selected->ShiftStart(cookie, start, &moved, nullptr);
        value.lVal = static_cast<LONG>(selectedAtom_);
        property->SetValue(cookie, selected, &value);
        selected->Release();
      }
    }

    range->Release();
  }
  property->Release();
}

void TextService::SetCompositionCaret(TfEditCookie cookie, ITfContext* context, int offset) {
  if (!composition_ || !context) return;
  ITfRange* range = nullptr;
  if (FAILED(composition_->GetRange(&range)) || !range) return;
  range->Collapse(cookie, TF_ANCHOR_START);
  LONG moved = 0;
  range->ShiftEnd(cookie, offset, &moved, nullptr);
  range->Collapse(cookie, TF_ANCHOR_END);
  TF_SELECTION selection {};
  selection.range = range;
  selection.style.ase = TF_AE_NONE;
  selection.style.fInterimChar = FALSE;
  context->SetSelection(cookie, 1, &selection);
  range->Release();
}

namespace {

bool RectUsable(const RECT& rect) {
  return rect.right > rect.left && rect.bottom > rect.top;
}

bool CaretScreenRect(RECT* rect) {
  GUITHREADINFO gui {};
  gui.cbSize = sizeof(gui);
  if (!GetGUIThreadInfo(GetCurrentThreadId(), &gui) || !gui.hwndCaret) return false;
  POINT topLeft {gui.rcCaret.left, gui.rcCaret.top};
  POINT bottomRight {gui.rcCaret.right, gui.rcCaret.bottom};
  if (!ClientToScreen(gui.hwndCaret, &topLeft) || !ClientToScreen(gui.hwndCaret, &bottomRight)) return false;
  rect->left = topLeft.x;
  rect->top = topLeft.y;
  rect->right = std::max(bottomRight.x, topLeft.x + 1);
  rect->bottom = std::max(bottomRight.y, topLeft.y + 1);
  return RectUsable(*rect);
}

}  // namespace

RECT TextService::CompositionRect(TfEditCookie cookie, ITfContext* context) {
  RECT rect {};
  ITfContextView* view = nullptr;
  ITfRange* range = nullptr;
  if (SUCCEEDED(context->GetActiveView(&view)) && view) {
    if (composition_) composition_->GetRange(&range);
    if (!range) {
      TF_SELECTION selection {};
      ULONG fetched = 0;
      if (SUCCEEDED(context->GetSelection(cookie, TF_DEFAULT_SELECTION, 1, &selection, &fetched)) && fetched) {
        range = selection.range;
      }
    }
    if (range) {
      ITfRange* caret = nullptr;
      BOOL clipped = FALSE;
      if (SUCCEEDED(range->Clone(&caret)) && caret) {
        caret->Collapse(cookie, TF_ANCHOR_END);
        if (FAILED(view->GetTextExt(cookie, caret, &rect, &clipped)) || !RectUsable(rect)) rect = {};
        caret->Release();
      }
      if (!RectUsable(rect)) {
        clipped = FALSE;
        if (FAILED(view->GetTextExt(cookie, range, &rect, &clipped)) || !RectUsable(rect)) rect = {};
      }
      range->Release();
    }
    view->Release();
  }
  if (!RectUsable(rect)) CaretScreenRect(&rect);
  if (!RectUsable(rect)) {
    POINT cursor {};
    GetCursorPos(&cursor);
    rect = RECT{cursor.x, cursor.y, cursor.x + 1, cursor.y + 16};
  }
  return rect;
}

STDMETHODIMP TextService::OnCompositionTerminated(TfEditCookie, ITfComposition*) {
  if (composition_) {
    composition_->Release();
    composition_ = nullptr;
  }
  if (!endingComposition_ && composer_) composer_->ResetComposition();
  if (candidates_) candidates_->Hide();
  return S_OK;
}

STDMETHODIMP TextService::EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** enumInfo) {
  if (!enumInfo) return E_INVALIDARG;
  *enumInfo = new DisplayAttributeEnumerator();
  return S_OK;
}

STDMETHODIMP TextService::GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** info) {
  if (!info) return E_INVALIDARG;
  if (guid == GUID_HsiaoHuaDisplayAttribute) {
    *info = new DisplayAttributeInfo(0);
    return S_OK;
  }
  if (guid == GUID_HsiaoHuaSelectedAttribute) {
    *info = new DisplayAttributeInfo(1);
    return S_OK;
  }

  *info = nullptr;
  return E_INVALIDARG;
}

HRESULT CreateTextService(REFIID riid, void** ppv) {
  auto* service = new TextService();
  const HRESULT hr = service->QueryInterface(riid, ppv);
  service->Release();
  return hr;
}

}  // namespace HsiaoHua

