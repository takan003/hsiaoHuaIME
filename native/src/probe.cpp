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
      TypeKeys(composer, {"s", "u", "3"});
      wanyung::KeyEvent restore;
      restore.key = "Backspace";
      restore.shift = true;
      composer.HandleKey(restore);
      if (composer.State().preedit != "ㄋㄧˇ") failures += Fail("shift backspace", composer.State().preedit, "ㄋㄧˇ");
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      wanyung::KeyEvent comma;
      comma.key = ",";
      comma.ctrl = true;
      const auto committed = composer.HandleKey(comma).commit;
      if (committed != "你，") failures += Fail("ctrl comma", committed, "你，");
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      composer.HandleKey(wanyung::KeyEvent{"Shift", true});
      const auto first = composer.HandleKeyUp(wanyung::KeyEvent{"Shift"}).commit;
      composer.HandleKey(wanyung::KeyEvent{"Shift", true});
      const auto second = composer.HandleKeyUp(wanyung::KeyEvent{"Shift"});
      if (first != "你" || !second.commit.empty() || second.mode != "zh") {
        failures += Fail("shift recommit", second.commit, "");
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
