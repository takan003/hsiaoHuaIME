#include "guids.h"
#include "text_service.h"

#include <msctf.h>
#include <olectl.h>
#include <windows.h>

#include <string>

namespace {

constexpr LANGID kLangId = 0x0404;
constexpr wchar_t kDescription[] = L"小花輸入法";
constexpr DWORD kIlotUninstall = 0x00000001;

void LogLine(const std::wstring& line) {
  wchar_t base[MAX_PATH] = {};
  if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH)) return;
  std::wstring dir = std::wstring(base) + L"\\HsiaoHuaIME";
  CreateDirectoryW(dir.c_str(), nullptr);
  std::wstring path = dir + L"\\register.log";
  HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                            nullptr);
  if (file == INVALID_HANDLE_VALUE) return;
  std::wstring text = line + L"\r\n";
  DWORD written = 0;
  WriteFile(file, text.c_str(), static_cast<DWORD>(text.size() * sizeof(wchar_t)), &written, nullptr);
  CloseHandle(file);
}

std::wstring GuidText(REFGUID guid) {
  wchar_t text[64] = {};
  StringFromGUID2(guid, text, 64);
  return text;
}

std::wstring ModulePath() {
  wchar_t path[MAX_PATH] = {};
  GetModuleFileNameW(HsiaoHua::ModuleInstance(), path, MAX_PATH);
  return path;
}

bool RegisterComServer() {
  const std::wstring clsid = L"CLSID\\" + GuidText(CLSID_HsiaoHuaTextService);
  HKEY key = nullptr;
  if (RegCreateKeyExW(HKEY_CLASSES_ROOT, clsid.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) !=
      ERROR_SUCCESS) {
    return false;
  }
  RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(kDescription),
                 static_cast<DWORD>((wcslen(kDescription) + 1) * sizeof(wchar_t)));
  HKEY inproc = nullptr;
  const LONG created =
      RegCreateKeyExW(key, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &inproc, nullptr);
  RegCloseKey(key);
  if (created != ERROR_SUCCESS) return false;
  const std::wstring module = ModulePath();
  RegSetValueExW(inproc, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(module.c_str()),
                 static_cast<DWORD>((module.size() + 1) * sizeof(wchar_t)));
  const wchar_t* model = L"Apartment";
  RegSetValueExW(inproc, L"ThreadingModel", 0, REG_SZ, reinterpret_cast<const BYTE*>(model),
                 static_cast<DWORD>((wcslen(model) + 1) * sizeof(wchar_t)));
  RegCloseKey(inproc);
  return true;
}

void UnregisterComServer() {
  const std::wstring clsid = L"CLSID\\" + GuidText(CLSID_HsiaoHuaTextService);
  const std::wstring inproc = clsid + L"\\InprocServer32";
  RegDeleteKeyW(HKEY_CLASSES_ROOT, inproc.c_str());
  RegDeleteKeyW(HKEY_CLASSES_ROOT, clsid.c_str());
}

bool RegisterProfile() {
  ITfInputProcessorProfileMgr* profiles = nullptr;
  HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                IID_ITfInputProcessorProfileMgr, reinterpret_cast<void**>(&profiles));
  if (FAILED(hr) || !profiles) return false;
  const std::wstring module = ModulePath();
  hr = profiles->RegisterProfile(CLSID_HsiaoHuaTextService, kLangId, GUID_HsiaoHuaProfile, kDescription,
                                 static_cast<ULONG>(wcslen(kDescription)), module.c_str(),
                                 static_cast<ULONG>(module.size()), 0, nullptr, 0, TRUE, 0);
  profiles->Release();
  return SUCCEEDED(hr);
}

void UnregisterProfile() {
  ITfInputProcessorProfileMgr* profiles = nullptr;
  if (FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                              IID_ITfInputProcessorProfileMgr, reinterpret_cast<void**>(&profiles))) ||
      !profiles) {
    return;
  }
  profiles->UnregisterProfile(CLSID_HsiaoHuaTextService, kLangId, GUID_HsiaoHuaProfile, 0);
  profiles->Release();
}

bool RegisterCategories() {
  ITfCategoryMgr* categories = nullptr;
  if (FAILED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr,
                              reinterpret_cast<void**>(&categories))) ||
      !categories) {
    return false;
  }
  const GUID guids[] = {GUID_TFCAT_TIP_KEYBOARD,
                        GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
                        GUID_TFCAT_TIPCAP_SECUREMODE,
                        GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
                        GUID_TFCAT_TIPCAP_INPUTMODECOMPARTMENT,
                        GUID_TFCAT_TIPCAP_COMLESS,
                        GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
                        GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT};
  bool ok = true;
  for (const GUID& guid : guids) {
    if (FAILED(categories->RegisterCategory(CLSID_HsiaoHuaTextService, guid, CLSID_HsiaoHuaTextService))) ok = false;
  }
  categories->Release();
  return ok;
}

void UnregisterCategories() {
  ITfCategoryMgr* categories = nullptr;
  if (FAILED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr,
                              reinterpret_cast<void**>(&categories))) ||
      !categories) {
    return;
  }
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_TIP_KEYBOARD, CLSID_HsiaoHuaTextService);
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
                                 CLSID_HsiaoHuaTextService);
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_TIPCAP_SECUREMODE, CLSID_HsiaoHuaTextService);
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
                                 CLSID_HsiaoHuaTextService);
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_TIPCAP_INPUTMODECOMPARTMENT,
                                 CLSID_HsiaoHuaTextService);
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_TIPCAP_COMLESS, CLSID_HsiaoHuaTextService);
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_TIPCAP_WOW16, CLSID_HsiaoHuaTextService);
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
                                 CLSID_HsiaoHuaTextService);
  categories->UnregisterCategory(CLSID_HsiaoHuaTextService, GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
                                 CLSID_HsiaoHuaTextService);
  categories->Release();
}

bool EnableProfile(bool enable) {
  using InstallFn = BOOL(CALLBACK*)(LPCWSTR, DWORD);
  HMODULE input = LoadLibraryExW(L"input.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!input) return false;
  auto install = reinterpret_cast<InstallFn>(GetProcAddress(input, "InstallLayoutOrTip"));
  bool ok = false;
  if (install) {
    const std::wstring profile =
        L"0x0404:" + GuidText(CLSID_HsiaoHuaTextService) + GuidText(GUID_HsiaoHuaProfile);
    ok = install(profile.c_str(), enable ? 0 : kIlotUninstall) == TRUE;
  }
  FreeLibrary(input);

  ITfInputProcessorProfiles* profiles = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                 IID_ITfInputProcessorProfiles, reinterpret_cast<void**>(&profiles))) &&
      profiles) {
    profiles->EnableLanguageProfile(CLSID_HsiaoHuaTextService, kLangId, GUID_HsiaoHuaProfile, enable ? TRUE : FALSE);
    profiles->Release();
  }
  return ok;
}

}  // namespace

STDAPI DllRegisterServer() {
  const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  const bool uninit = SUCCEEDED(co);
  bool ok = RegisterComServer() && RegisterCategories() && RegisterProfile() && EnableProfile(true);
  LogLine(ok ? L"register ok" : L"register failed");
  if (uninit) CoUninitialize();
  return ok ? S_OK : E_FAIL;
}

STDAPI DllUnregisterServer() {
  const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  const bool uninit = SUCCEEDED(co);
  EnableProfile(false);
  UnregisterProfile();
  UnregisterCategories();
  UnregisterComServer();
  LogLine(L"unregister done");
  if (uninit) CoUninitialize();
  return S_OK;
}
