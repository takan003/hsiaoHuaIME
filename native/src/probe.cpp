#include "engine/composer.h"
#include "engine/dictionary.h"
#include "engine/utf8.h"

#include <windows.h>

#include <iostream>
#include <string>
#include <vector>

namespace {

std::wstring DictPath() {
  wchar_t module[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, module, MAX_PATH);
  std::wstring path(module);
  const auto slash = path.find_last_of(L"\\/");
  if (slash != std::wstring::npos) path.resize(slash + 1);
  path += L"dict.bin";
  return path;
}

std::string TypeKeys(wanyung::Composer& composer, const std::vector<std::string>& keys) {
  std::string committed;
  for (const auto& key : keys) {
    wanyung::KeyEvent event;
    event.key = key;
    committed += composer.HandleKey(event).commit;
  }
  return committed;
}

int Fail(const std::string& name, const std::string& actual, const std::string& expected) {
  std::cerr << "FAIL " << name << " expected [" << expected << "] actual [" << actual << "]\n";
  return 1;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  wanyung::Dictionary dict;
  if (!dict.Load(DictPath())) {
    std::wcerr << L"cannot load " << DictPath() << L"\n";
    return 2;
  }

  if (argc >= 2 && std::wstring(argv[1]) == L"--self-test") {
    int failures = 0;
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      if (composer.State().converted != "你好") failures += Fail("你好", composer.State().converted, "你好");
      const auto committed = composer.HandleKey(wanyung::KeyEvent{"Enter"}).commit;
      if (committed != "你好") failures += Fail("你好 commit", committed, "你好");
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "c", "l"});
      composer.HandleKey(wanyung::KeyEvent{" "});
      if (composer.State().converted != "你好") failures += Fail("你好 toneless", composer.State().converted, "你好");
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"t", ";", "6", "m", "/", "4", "h", "6", "m", "3"});
      if (composer.State().converted != "常用詞語") {
        failures += Fail("常用詞語", composer.State().converted, "常用詞語");
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"e", "j", "0", "m", "6"});
      if (composer.State().converted != "關於") failures += Fail("關於", composer.State().converted, "關於");
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"g", "k", "4", "2", "u", "/", "4"});
      if (composer.State().converted != "設定") failures += Fail("設定", composer.State().converted, "設定");
    }
    {
      wanyung::Composer composer(&dict);
      composer.HandleKey(wanyung::KeyEvent{"Shift", true});
      composer.HandleKeyUp(wanyung::KeyEvent{"Shift"});
      if (composer.State().mode != "en") failures += Fail("shift mode", composer.State().mode, "en");
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      composer.HandleKey(wanyung::KeyEvent{"Backspace"});
      const auto& afterOne = composer.State();
      if (afterOne.converted != "你" || !afterOne.preedit.empty()) {
        failures += Fail("backspace character", afterOne.composition, "你");
      }
      composer.HandleKey(wanyung::KeyEvent{"Backspace"});
      if (!composer.State().composition.empty()) {
        failures += Fail("backspace clear", composer.State().composition, "");
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      wanyung::KeyEvent restore;
      restore.key = "Backspace";
      restore.shift = true;
      composer.HandleKey(restore);
      if (composer.State().converted != "你" || !composer.State().preedit.empty()) {
        failures += Fail("shift backspace", composer.State().composition, "你");
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      composer.HandleKey(wanyung::KeyEvent{"Shift", true});
      wanyung::KeyEvent restore;
      restore.key = "Backspace";
      restore.shift = true;
      composer.HandleKey(restore);
      composer.HandleKey(wanyung::KeyEvent{"Shift", true});
      const auto& released = composer.HandleKeyUp(wanyung::KeyEvent{"Shift"});
      if (released.mode != "zh" || !released.commit.empty() || !released.composition.empty()) {
        failures += Fail("shift backspace release", released.composition, "");
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      wanyung::KeyEvent comma;
      comma.key = ",";
      comma.ctrl = true;
      const auto& marked = composer.HandleKey(comma);
      if (!marked.commit.empty() || marked.composition != "你，") {
        failures += Fail("ctrl comma", marked.composition, "你，");
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      wanyung::KeyEvent colon;
      colon.key = "l";
      colon.ctrl = true;
      const auto& marked = composer.HandleKey(colon);
      if (!marked.commit.empty() || marked.composition != "你：") {
        failures += Fail("ctrl L", marked.composition, "你：");
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      composer.HandleKey(wanyung::KeyEvent{"Shift", true});
      const auto english = composer.HandleKeyUp(wanyung::KeyEvent{"Shift"});
      const auto mixed = composer.HandleKey(wanyung::KeyEvent{"a"});
      composer.HandleKey(wanyung::KeyEvent{"Shift", true});
      const auto chinese = composer.HandleKeyUp(wanyung::KeyEvent{"Shift"});
      TypeKeys(composer, {"c", "l", "3"});
      const auto committed = composer.HandleKey(wanyung::KeyEvent{"Enter"}).commit;
      if (!english.commit.empty() || english.mode != "en" || english.composition != "你" || mixed.composition != "你a" ||
          chinese.mode != "zh" || !chinese.commit.empty() || chinese.composition != "你a" || committed != "你a好") {
        failures += Fail("shift mixed english", committed, "你a好");
      }
    }
    if (failures == 0) std::cout << "native self-test passed\n";
    return failures == 0 ? 0 : 1;
  }

  wanyung::Composer composer(&dict);
  for (int i = 1; i < argc; ++i) {
    wanyung::KeyEvent event;
    event.key = wanyung::WideToUtf8(argv[i]);
    const auto& state = composer.HandleKey(event);
    std::cout << event.key << " => " << state.composition << " | " << state.commit << "\n";
  }
  return 0;
}
