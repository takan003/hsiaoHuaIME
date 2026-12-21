#include "engine/composer.h"
#include "engine/dictionary.h"
#include "engine/utf8.h"

#include <windows.h>

#include <algorithm>
#include <fstream>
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
  if (argc >= 2 && std::wstring(argv[1]) == L"--self-test") {
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    std::wstring dir = std::wstring(temp) + L"HsiaoHuaSelfTest";
    CreateDirectoryW(dir.c_str(), nullptr);
    SetEnvironmentVariableW(L"LOCALAPPDATA", dir.c_str());
    DeleteFileW((dir + L"\\HsiaoHuaIME\\settings.json").c_str());
  }
  wanyung::Dictionary dict;
  if (!dict.Load(DictPath())) {
    std::wcerr << L"cannot load " << DictPath() << L"\n";
    return 2;
  }

  if (argc >= 2 && std::wstring(argv[1]) == L"--self-test") {
    dict.SetPersonalFreqEnabled(false);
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
      TypeKeys(composer, {"f", "u", "/", "3", "r", "u", ",", "3", "v", "u", " "});
      const auto converted = composer.State().converted;
      const auto chars = wanyung::Utf8Chars(converted);
      const auto first = dict.LookupChars("ㄑㄧㄥˇ", false);
      const auto second = dict.LookupChars("ㄐㄧㄝˇ", false);
      const auto third = dict.LookupChars("ㄒㄧ", false);
      const bool matched = chars.size() == 3 && converted != "清潔西" &&
                           std::find(first.begin(), first.end(), chars[0]) != first.end() &&
                           std::find(second.begin(), second.end(), chars[1]) != second.end() &&
                           std::find(third.begin(), third.end(), chars[2]) != third.end();
      if (!matched) failures += Fail("marked tone", converted, "tone-matched ㄑㄧㄥˇ ㄐㄧㄝˇ ㄒㄧ");
    }
    {
      wanyung::Composer composer(&dict);
      const auto tone = composer.HandleKey(wanyung::KeyEvent{"3"}).commit;
      if (tone != "ˇ") failures += Fail("bare tone", tone, "ˇ");
    }
    {
      wanyung::Composer idle(&dict);
      if (idle.Consumes(wanyung::KeyEvent{"ArrowDown"})) {
        failures += Fail("idle down", "consumed", "passed through");
      }
      wanyung::Composer composing(&dict);
      TypeKeys(composing, {"s", "u", "3"});
      if (!composing.Consumes(wanyung::KeyEvent{"ArrowDown"})) {
        failures += Fail("composing down", "passed through", "consumed");
      }
      composing.HandleKey(wanyung::KeyEvent{"ArrowDown"});
      if (!composing.State().candidatesOpen) failures += Fail("composing down opens", "closed", "open");
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      composer.HandleKey(wanyung::KeyEvent{"Home"});
      if (composer.State().caret != 0) failures += Fail("home caret", std::to_string(composer.State().caret), "0");
      composer.HandleKey(wanyung::KeyEvent{"ArrowDown"});
      if (!composer.State().candidatesOpen || composer.State().targetText != "你") {
        failures += Fail("home candidate", composer.State().targetText, "你");
      }
      if (!composer.Consumes(wanyung::KeyEvent{"Home"})) failures += Fail("home consumes", "no", "yes");
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      composer.HandleKey(wanyung::KeyEvent{"ArrowDown"});
      bool found = false;
      const auto& candidates = composer.State().candidates;
      const int limit = std::min(9, static_cast<int>(candidates.size()));
      for (int i = 0; i < limit; ++i) {
        if (candidates[static_cast<size_t>(i)].text == "你好") found = true;
      }
      if (!found) failures += Fail("phrase candidate", "missing from first page", "你好");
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
      restore.ctrl = true;
      composer.HandleKey(restore);
      if (composer.State().converted != "你" || composer.State().preedit != "ㄏㄠˇ") {
        failures += Fail("ctrl backspace", composer.State().composition, "你ㄏㄠˇ");
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      wanyung::KeyEvent restoreAll;
      restoreAll.key = "ArrowDown";
      restoreAll.ctrl = true;
      if (!composer.Consumes(restoreAll)) failures += Fail("ctrl down consumes", "passed through", "consumed");
      composer.HandleKey(restoreAll);
      if (composer.State().composition != "ㄋㄧˇㄏㄠˇ") {
        failures += Fail("ctrl down", composer.State().composition, "ㄋㄧˇㄏㄠˇ");
      }
      wanyung::Composer idle(&dict);
      if (idle.Consumes(restoreAll)) failures += Fail("idle ctrl down", "consumed", "passed through");
    }
    {
      wanyung::Composer composer(&dict);
      wanyung::KeyEvent space;
      space.key = " ";
      space.shift = true;
      composer.HandleKey(space);
      composer.HandleKey(wanyung::KeyEvent{"Shift", true});
      composer.HandleKeyUp(wanyung::KeyEvent{"Shift"});
      const auto typed = composer.HandleKey(wanyung::KeyEvent{"b"});
      if (!composer.State().fullWidth || typed.commit != "ｂ") {
        failures += Fail("shift space", typed.commit, "ｂ");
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
    {
      wanyung::Composer composer(&dict);
      composer.HandleKey(wanyung::KeyEvent{"u"});
      composer.HandleKey(wanyung::KeyEvent{"ArrowDown"});
      const auto opened = composer.State();
      if (!opened.candidatesOpen || opened.candidates.size() <= 9) {
        failures += Fail("candidate page open", std::to_string(opened.candidates.size()), ">9");
      } else {
        const std::string tenth = opened.candidates[9].text;
        composer.HandleKey(wanyung::KeyEvent{" "});
        if (composer.State().candidateIndex != 9) {
          failures += Fail("candidate page space", std::to_string(composer.State().candidateIndex), "9");
        }
        composer.HandleKey(wanyung::KeyEvent{"ArrowDown"});
        if (composer.State().candidateIndex != 10) {
          failures += Fail("candidate page down", std::to_string(composer.State().candidateIndex), "10");
        }
        composer.HandleKey(wanyung::KeyEvent{"ArrowUp"});
        if (composer.State().candidateIndex != 9) {
          failures += Fail("candidate page up", std::to_string(composer.State().candidateIndex), "9");
        }
        composer.HandleKey(wanyung::KeyEvent{"ArrowRight"});
        if (composer.State().candidateIndex != 18) {
          failures += Fail("candidate page right", std::to_string(composer.State().candidateIndex), "18");
        }
        composer.HandleKey(wanyung::KeyEvent{"ArrowLeft"});
        if (composer.State().candidateIndex != 9) {
          failures += Fail("candidate page left", std::to_string(composer.State().candidateIndex), "9");
        }
        composer.HandleKey(wanyung::KeyEvent{"1"});
        if (composer.State().composition != tenth) {
          failures += Fail("candidate page select", composer.State().composition, tenth);
        }
      }
    }
    {
      if (!wanyung::IsHanChar("𰻞") || wanyung::IsHanChar("🤞")) {
        failures += Fail("han range", wanyung::IsHanChar("𰻞") ? "emoji accepted" : "rare han rejected", "rare han only");
      }
      if (wanyung::Utf16Length("🤞") != 2 || wanyung::Utf16Offset("你🤞", 2) != 3) {
        failures += Fail("utf16 emoji", std::to_string(wanyung::Utf16Offset("你🤞", 2)), "3");
      }
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"1", "j", "4"});
      composer.HandleKey(wanyung::KeyEvent{"ArrowDown"});
      int emojiIndex = -1;
      const auto& candidates = composer.State().candidates;
      for (int i = 0; i < static_cast<int>(candidates.size()); ++i) {
        if (candidates[static_cast<size_t>(i)].text == "🙅‍♀️") emojiIndex = i;
      }
      if (emojiIndex < 0) {
        failures += Fail("emoji candidate", "missing", "🙅‍♀️");
      } else {
        composer.ChooseCandidate(emojiIndex);
        if (composer.State().composition != "🙅‍♀️" || !composer.State().commit.empty()) {
          failures += Fail("emoji composition", composer.State().composition + composer.State().commit, "🙅‍♀️");
        }
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      for (const char* symbol : {".", "*", "+", "-", "/"}) {
        wanyung::KeyEvent event;
        event.key = symbol;
        event.literal = true;
        composer.HandleKey(event);
      }
      if (composer.State().composition != "你.*+-/" || !composer.State().commit.empty()) {
        failures += Fail("numpad literals", composer.State().composition + composer.State().commit, "你.*+-/");
      }
    }
    {
      wanyung::Composer composer(&dict);
      composer.HandleKey(wanyung::KeyEvent{"u"});
      composer.HandleKey(wanyung::KeyEvent{"ArrowDown"});
      const auto& candidates = composer.State().candidates;
      bool readingOnFirstPage = false;
      const int limit = std::min(9, static_cast<int>(candidates.size()));
      for (int i = 0; i < limit; ++i) {
        if (candidates[static_cast<size_t>(i)].text == "ㄧˉ") readingOnFirstPage = true;
      }
      if (candidates.size() <= 9 || !readingOnFirstPage) {
        failures += Fail("reading candidate", readingOnFirstPage ? "only one page" : "missing", "ㄧˉ on page 1");
      } else {
        int index = -1;
        for (int i = 0; i < static_cast<int>(candidates.size()); ++i) {
          if (candidates[static_cast<size_t>(i)].text == "ㄧˉ") index = i;
        }
        composer.ChooseCandidate(index);
        if (composer.State().composition != "ㄧˉ") {
          failures += Fail("reading choice", composer.State().composition, "ㄧˉ");
        }
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"2", "u", "4"});
      wanyung::KeyEvent digit;
      digit.key = "1";
      digit.literal = true;
      composer.HandleKey(digit);
      if (composer.State().composition != "第1") {
        failures += Fail("ordinal digit", composer.State().composition, "第1");
      }
      composer.HandleKey(wanyung::KeyEvent{"Home"});
      composer.HandleKey(wanyung::KeyEvent{"ArrowDown"});
      if (composer.State().candidates.empty() || composer.State().candidates.front().text != "第") {
        failures += Fail("ordinal candidate", composer.State().candidates.empty() ? "" : composer.State().candidates.front().text, "第");
      }
      wanyung::Composer chinese(&dict);
      TypeKeys(chinese, {"2", "u", "4", "-", "4"});
      if (chinese.State().composition != "第二") {
        failures += Fail("ordinal chinese", chinese.State().composition, "第二");
      }
      wanyung::Composer formal(&dict);
      TypeKeys(formal, {"2", "u", "4"});
      formal.InsertPaste("壹");
      if (formal.State().composition != "第壹") {
        failures += Fail("ordinal formal", formal.State().composition, "第壹");
      }
    }
    {
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      const auto& pasted = composer.InsertPaste("ABC");
      if (pasted.composition != "你ABC" || !pasted.commit.empty() || !pasted.composing) {
        failures += Fail("paste mix", pasted.composition + pasted.commit, "你ABC");
      }
    }
    {
      const std::wstring dir = wanyung::UserDataDir();
      std::ofstream out(dir + L"\\settings.json", std::ios::binary);
      out << "{\"symbolHotkeys\":[{\"chord\":\"Ctrl+]\",\"symbol\":\"」\"},{\"chord\":\"Ctrl+9\",\"symbol\":\"★\"}]}";
      out.close();
      dict.ReloadUserData();
      wanyung::Composer composer(&dict);
      wanyung::KeyEvent quote;
      quote.key = "]";
      quote.ctrl = true;
      const auto& quoted = composer.HandleKey(quote);
      if (quoted.commit != "」") failures += Fail("saved quote hotkey", quoted.commit, "」");
      wanyung::Composer custom(&dict);
      wanyung::KeyEvent star;
      star.key = "9";
      star.ctrl = true;
      const auto& marked = custom.HandleKey(star);
      if (marked.commit != "★") failures += Fail("saved custom symbol", marked.commit, "★");
    }
    {
      const std::wstring dir = wanyung::UserDataDir();
      std::ofstream phrases(dir + L"\\custom-phrases.json", std::ios::binary);
      phrases << "[{\"text\":\"張家誠\",\"reading\":\"ㄓㄤ ㄐㄧㄚ ㄔㄥˊ\"}]";
      phrases.close();
      std::ofstream freq(dir + L"\\user-freq.json", std::ios::binary);
      freq << "{\"added\":{\"張家誠\":5000}}";
      freq.close();
      dict.SetPersonalFreqEnabled(true);
      dict.ReloadUserData();
      wanyung::Composer composer(&dict);
      TypeKeys(composer, {"5", ";"});
      composer.HandleKey(wanyung::KeyEvent{" "});
      if (composer.State().converted != "張" || composer.State().suggestion != "家誠") {
        failures += Fail("phrase suggestion", composer.State().converted + composer.State().suggestion, "張家誠");
      }
      wanyung::KeyEvent control;
      control.key = "Control";
      control.ctrl = true;
      composer.HandleKey(control);
      composer.HandleKeyUp(control);
      if (composer.State().composition != "張家誠") {
        failures += Fail("ctrl accept suggestion", composer.State().composition, "張家誠");
      }
      const auto committed = composer.HandleKey(wanyung::KeyEvent{"Enter"}).commit;
      if (committed != "張家誠") failures += Fail("accepted suggestion commit", committed, "張家誠");

      wanyung::Composer later(&dict);
      TypeKeys(later, {"2", "8", "4", "g", "j", "9", "4"});
      if (later.State().composition != "大率" || later.State().suggestion != "領") {
        failures += Fail("later phrase suggestion", later.State().composition + later.State().suggestion, "大率領");
      }
      wanyung::Composer afterComma(&dict);
      TypeKeys(afterComma, {"5", ";"});
      afterComma.HandleKey(wanyung::KeyEvent{" "});
      afterComma.InsertPaste("，");
      TypeKeys(afterComma, {"g", "j", "9", "4"});
      if (afterComma.State().composition != "張，率" || afterComma.State().suggestion != "領") {
        failures += Fail("suggestion after punctuation", afterComma.State().composition + afterComma.State().suggestion,
                         "張，率領");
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
