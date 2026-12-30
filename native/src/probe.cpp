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

std::string TypeKeys(HsiaoHua::Composer& composer, const std::vector<std::string>& keys) {
  std::string committed;
  for (const auto& key : keys) {
    HsiaoHua::KeyEvent event;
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
  HsiaoHua::Dictionary dict;
  if (!dict.Load(DictPath())) {
    std::wcerr << L"cannot load " << DictPath() << L"\n";
    return 2;
  }

  if (argc >= 2 && std::wstring(argv[1]) == L"--self-test") {
    dict.SetPersonalFreqEnabled(false);
    int failures = 0;
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      if (composer.State().converted != "你好") failures += Fail("你好", composer.State().converted, "你好");
      const auto committed = composer.HandleKey(HsiaoHua::KeyEvent{"Enter"}).commit;
      if (committed != "你好") failures += Fail("你好 commit", committed, "你好");
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "c", "l"});
      composer.HandleKey(HsiaoHua::KeyEvent{" "});
      if (composer.State().converted != "你好") failures += Fail("你好 toneless", composer.State().converted, "你好");
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"f", "u", "/", "3", "r", "u", ",", "3", "v", "u", " "});
      const auto converted = composer.State().converted;
      const auto chars = HsiaoHua::Utf8Chars(converted);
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
      HsiaoHua::Composer composer(&dict);
      const auto tone = composer.HandleKey(HsiaoHua::KeyEvent{"3"}).commit;
      if (tone != "ˇ") failures += Fail("bare tone", tone, "ˇ");
    }
    {
      HsiaoHua::Composer idle(&dict);
      if (idle.Consumes(HsiaoHua::KeyEvent{"ArrowDown"})) {
        failures += Fail("idle down", "consumed", "passed through");
      }
      HsiaoHua::Composer composing(&dict);
      TypeKeys(composing, {"s", "u", "3"});
      if (!composing.Consumes(HsiaoHua::KeyEvent{"ArrowDown"})) {
        failures += Fail("composing down", "passed through", "consumed");
      }
      composing.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
      if (!composing.State().candidatesOpen) failures += Fail("composing down opens", "closed", "open");
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      composer.HandleKey(HsiaoHua::KeyEvent{"Home"});
      if (composer.State().caret != 0) failures += Fail("home caret", std::to_string(composer.State().caret), "0");
      composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
      if (!composer.State().candidatesOpen || composer.State().targetText != "你") {
        failures += Fail("home candidate", composer.State().targetText, "你");
      }
      if (!composer.Consumes(HsiaoHua::KeyEvent{"Home"})) failures += Fail("home consumes", "no", "yes");
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
      bool found = false;
      const auto& candidates = composer.State().candidates;
      const int limit = std::min(10, static_cast<int>(candidates.size()));
      for (int i = 0; i < limit; ++i) {
        if (candidates[static_cast<size_t>(i)].text == "你好") found = true;
      }
      if (!found) failures += Fail("phrase candidate", "missing from first page", "你好");
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"t", ";", "6", "m", "/", "4", "h", "6", "m", "3"});
      if (composer.State().converted != "常用詞語") {
        failures += Fail("常用詞語", composer.State().converted, "常用詞語");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"e", "j", "0", "m", "6"});
      if (composer.State().converted != "關於") failures += Fail("關於", composer.State().converted, "關於");
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"g", "k", "4", "2", "u", "/", "4"});
      if (composer.State().converted != "設定") failures += Fail("設定", composer.State().converted, "設定");
    }
    {
      HsiaoHua::Composer composer(&dict);
      composer.HandleKey(HsiaoHua::KeyEvent{"Shift", true});
      composer.HandleKeyUp(HsiaoHua::KeyEvent{"Shift"});
      if (composer.State().mode != "en") failures += Fail("shift mode", composer.State().mode, "en");
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      composer.HandleKey(HsiaoHua::KeyEvent{"Backspace"});
      const auto& afterOne = composer.State();
      if (afterOne.converted != "你" || !afterOne.preedit.empty()) {
        failures += Fail("backspace character", afterOne.composition, "你");
      }
      composer.HandleKey(HsiaoHua::KeyEvent{"Backspace"});
      if (!composer.State().composition.empty()) {
        failures += Fail("backspace clear", composer.State().composition, "");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      if (!composer.Consumes(HsiaoHua::KeyEvent{"Delete"})) {
        failures += Fail("delete consumes", "passed through", "consumed");
      }
      composer.HandleKey(HsiaoHua::KeyEvent{"Home"});
      composer.HandleKey(HsiaoHua::KeyEvent{"Delete"});
      if (composer.State().composition != "好") {
        failures += Fail("delete character", composer.State().composition, "好");
      }
      HsiaoHua::Composer idle(&dict);
      if (idle.Consumes(HsiaoHua::KeyEvent{"Delete"})) {
        failures += Fail("idle delete", "consumed", "passed through");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      HsiaoHua::KeyEvent restore;
      restore.key = "Backspace";
      restore.ctrl = true;
      composer.HandleKey(restore);
      if (composer.State().converted != "你" || composer.State().preedit != "ㄏㄠˇ") {
        failures += Fail("ctrl backspace", composer.State().composition, "你ㄏㄠˇ");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3", "c", "l", "3"});
      HsiaoHua::KeyEvent restoreAll;
      restoreAll.key = "ArrowDown";
      restoreAll.ctrl = true;
      if (!composer.Consumes(restoreAll)) failures += Fail("ctrl down consumes", "passed through", "consumed");
      composer.HandleKey(restoreAll);
      if (composer.State().composition != "ㄋㄧˇㄏㄠˇ") {
        failures += Fail("ctrl down", composer.State().composition, "ㄋㄧˇㄏㄠˇ");
      }
      HsiaoHua::Composer idle(&dict);
      if (idle.Consumes(restoreAll)) failures += Fail("idle ctrl down", "consumed", "passed through");
    }
    {
      HsiaoHua::Composer composer(&dict);
      HsiaoHua::KeyEvent space;
      space.key = " ";
      space.shift = true;
      composer.HandleKey(space);
      composer.HandleKey(HsiaoHua::KeyEvent{"Shift", true});
      composer.HandleKeyUp(HsiaoHua::KeyEvent{"Shift"});
      const auto typed = composer.HandleKey(HsiaoHua::KeyEvent{"b"});
      if (!composer.State().fullWidth || typed.commit != "ｂ") {
        failures += Fail("shift space", typed.commit, "ｂ");
      }
      HsiaoHua::Composer english(&dict);
      english.HandleKey(HsiaoHua::KeyEvent{"Shift", true});
      english.HandleKeyUp(HsiaoHua::KeyEvent{"Shift"});
      HsiaoHua::KeyEvent wideSpace;
      wideSpace.key = " ";
      wideSpace.shift = true;
      english.HandleKey(wideSpace);
      if (english.State().mode != "en" || !english.State().fullWidth) {
        failures += Fail("english fullwidth mode", english.State().mode, "en");
      }
      if (!english.Consumes(HsiaoHua::KeyEvent{"a"})) {
        failures += Fail("english fullwidth consumes", "passed through", "consumed");
      }
      const auto wide = english.HandleKey(HsiaoHua::KeyEvent{"a"});
      if (wide.commit != "ａ") failures += Fail("english fullwidth letter", wide.commit, "ａ");
      HsiaoHua::Composer half(&dict);
      half.HandleKey(HsiaoHua::KeyEvent{"Shift", true});
      half.HandleKeyUp(HsiaoHua::KeyEvent{"Shift"});
      if (half.Consumes(HsiaoHua::KeyEvent{"a"})) {
        failures += Fail("english halfwidth", "consumed", "passed through");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      composer.HandleKey(HsiaoHua::KeyEvent{"Shift", true});
      HsiaoHua::KeyEvent restore;
      restore.key = "Backspace";
      restore.shift = true;
      composer.HandleKey(restore);
      composer.HandleKey(HsiaoHua::KeyEvent{"Shift", true});
      const auto& released = composer.HandleKeyUp(HsiaoHua::KeyEvent{"Shift"});
      if (released.mode != "zh" || !released.commit.empty() || !released.composition.empty()) {
        failures += Fail("shift backspace release", released.composition, "");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      HsiaoHua::KeyEvent comma;
      comma.key = ",";
      comma.ctrl = true;
      const auto& marked = composer.HandleKey(comma);
      if (!marked.commit.empty() || marked.composition != "你，") {
        failures += Fail("ctrl comma", marked.composition, "你，");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      HsiaoHua::KeyEvent colon;
      colon.key = "l";
      colon.ctrl = true;
      const auto& marked = composer.HandleKey(colon);
      if (!marked.commit.empty() || marked.composition != "你：") {
        failures += Fail("ctrl L", marked.composition, "你：");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      composer.HandleKey(HsiaoHua::KeyEvent{"Shift", true});
      const auto english = composer.HandleKeyUp(HsiaoHua::KeyEvent{"Shift"});
      const auto mixed = composer.HandleKey(HsiaoHua::KeyEvent{"a"});
      composer.HandleKey(HsiaoHua::KeyEvent{"Shift", true});
      const auto chinese = composer.HandleKeyUp(HsiaoHua::KeyEvent{"Shift"});
      TypeKeys(composer, {"c", "l", "3"});
      const auto committed = composer.HandleKey(HsiaoHua::KeyEvent{"Enter"}).commit;
      if (!english.commit.empty() || english.mode != "en" || english.composition != "你" || mixed.composition != "你a" ||
          chinese.mode != "zh" || !chinese.commit.empty() || chinese.composition != "你a" || committed != "你a好") {
        failures += Fail("shift mixed english", committed, "你a好");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      composer.HandleKey(HsiaoHua::KeyEvent{"u"});
      composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
      const auto opened = composer.State();
      if (!opened.candidatesOpen || opened.candidates.size() <= 10) {
        failures += Fail("candidate page open", std::to_string(opened.candidates.size()), ">10");
      } else {
        const std::string eleventh = opened.candidates[10].text;
        composer.HandleKey(HsiaoHua::KeyEvent{" "});
        if (composer.State().candidateIndex != 10) {
          failures += Fail("candidate page space", std::to_string(composer.State().candidateIndex), "10");
        }
        composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
        if (composer.State().candidateIndex != 11) {
          failures += Fail("candidate page down", std::to_string(composer.State().candidateIndex), "11");
        }
        composer.HandleKey(HsiaoHua::KeyEvent{"ArrowUp"});
        if (composer.State().candidateIndex != 10) {
          failures += Fail("candidate page up", std::to_string(composer.State().candidateIndex), "10");
        }
        composer.HandleKey(HsiaoHua::KeyEvent{"ArrowUp"});
        if (composer.State().candidateIndex != 9) {
          failures += Fail("candidate page up boundary", std::to_string(composer.State().candidateIndex), "9");
        }
        composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
        if (composer.State().candidateIndex != 10) {
          failures += Fail("candidate page down boundary", std::to_string(composer.State().candidateIndex), "10");
        }
        composer.HandleKey(HsiaoHua::KeyEvent{"ArrowRight"});
        const std::string expectedRight = opened.candidates.size() > 20 ? "20" : "0";
        if (std::to_string(composer.State().candidateIndex) != expectedRight) {
          failures += Fail("candidate page right", std::to_string(composer.State().candidateIndex), expectedRight);
        }
        composer.HandleKey(HsiaoHua::KeyEvent{"ArrowLeft"});
        if (composer.State().candidateIndex != 10) {
          failures += Fail("candidate page left", std::to_string(composer.State().candidateIndex), "10");
        }
        composer.HandleKey(HsiaoHua::KeyEvent{"1"});
        if (composer.State().composition != eleventh) {
          failures += Fail("candidate page select", composer.State().composition, eleventh);
        }
      }
    }
    {
      if (!HsiaoHua::IsHanChar("𰻞") || HsiaoHua::IsHanChar("🤞")) {
        failures += Fail("han range", HsiaoHua::IsHanChar("𰻞") ? "emoji accepted" : "rare han rejected", "rare han only");
      }
      if (HsiaoHua::Utf16Length("🤞") != 2 || HsiaoHua::Utf16Offset("你🤞", 2) != 3) {
        failures += Fail("utf16 emoji", std::to_string(HsiaoHua::Utf16Offset("你🤞", 2)), "3");
      }
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"1", "j", "4"});
      composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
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
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      for (const char* symbol : {".", "*", "+", "-", "/"}) {
        HsiaoHua::KeyEvent event;
        event.key = symbol;
        event.literal = true;
        composer.HandleKey(event);
      }
      if (composer.State().composition != "你.*+-/" || !composer.State().commit.empty()) {
        failures += Fail("numpad literals", composer.State().composition + composer.State().commit, "你.*+-/");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      composer.HandleKey(HsiaoHua::KeyEvent{"u"});
      composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
      const auto& candidates = composer.State().candidates;
      bool readingOnFirstPage = false;
      const int limit = std::min(10, static_cast<int>(candidates.size()));
      for (int i = 0; i < limit; ++i) {
        if (candidates[static_cast<size_t>(i)].text == "ㄧˉ") readingOnFirstPage = true;
      }
      if (candidates.size() <= 10 || !readingOnFirstPage) {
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
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"2", "u", "4"});
      HsiaoHua::KeyEvent digit;
      digit.key = "1";
      digit.literal = true;
      composer.HandleKey(digit);
      if (composer.State().composition != "第1") {
        failures += Fail("ordinal digit", composer.State().composition, "第1");
      }
      composer.HandleKey(HsiaoHua::KeyEvent{"Home"});
      composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
      if (composer.State().candidates.empty() || composer.State().candidates.front().text != "第") {
        failures += Fail("ordinal candidate", composer.State().candidates.empty() ? "" : composer.State().candidates.front().text, "第");
      }
      HsiaoHua::Composer chinese(&dict);
      TypeKeys(chinese, {"2", "u", "4", "-", "4"});
      if (chinese.State().composition != "第二") {
        failures += Fail("ordinal chinese", chinese.State().composition, "第二");
      }
      HsiaoHua::Composer formal(&dict);
      TypeKeys(formal, {"2", "u", "4"});
      formal.InsertPaste("壹");
      if (formal.State().composition != "第壹") {
        failures += Fail("ordinal formal", formal.State().composition, "第壹");
      }
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"s", "u", "3"});
      const auto& pasted = composer.InsertPaste("ABC");
      if (pasted.composition != "你ABC" || !pasted.commit.empty() || !pasted.composing) {
        failures += Fail("paste mix", pasted.composition + pasted.commit, "你ABC");
      }
    }
    {
      const std::wstring dir = HsiaoHua::UserDataDir();
      std::ofstream out(dir + L"\\settings.json", std::ios::binary);
      out << "{\"symbolHotkeys\":[{\"chord\":\"Ctrl+]\",\"symbol\":\"」\"},{\"chord\":\"Ctrl+9\",\"symbol\":\"★\"}]}";
      out.close();
      dict.ReloadUserData();
      HsiaoHua::Composer composer(&dict);
      HsiaoHua::KeyEvent quote;
      quote.key = "]";
      quote.ctrl = true;
      const auto& quoted = composer.HandleKey(quote);
      if (quoted.commit != "」") failures += Fail("saved quote hotkey", quoted.commit, "」");
      HsiaoHua::Composer custom(&dict);
      HsiaoHua::KeyEvent star;
      star.key = "9";
      star.ctrl = true;
      const auto& marked = custom.HandleKey(star);
      if (marked.commit != "★") failures += Fail("saved custom symbol", marked.commit, "★");
    }
    {
      HsiaoHua::Composer composer(&dict);
      TypeKeys(composer, {"g", "4"});
      composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
      int shi = -1;
      for (int i = 0; i < static_cast<int>(composer.State().candidates.size()); ++i) {
        if (composer.State().candidates[static_cast<size_t>(i)].text == "事") shi = i;
      }
      if (shi < 0) failures += Fail("association pick 事", "missing", "事");
      else composer.ChooseCandidate(shi);
      if (composer.State().composition != "事") failures += Fail("association seed", composer.State().composition, "事");
      composer.HandleKey(HsiaoHua::KeyEvent{"ArrowUp"});
      const auto opened = composer.State();
      bool hasFact = false;
      bool hasThing = false;
      for (const auto& item : opened.candidates) {
        if (item.text == "事實") hasFact = true;
        if (item.text == "事情") hasThing = true;
      }
      if (!opened.candidatesOpen || !hasFact || !hasThing) {
        failures += Fail("association menu", opened.candidatesOpen ? "missing 事實/事情" : "closed", "事實 and 事情");
      } else {
        int index = -1;
        for (int i = 0; i < static_cast<int>(opened.candidates.size()); ++i) {
          if (opened.candidates[static_cast<size_t>(i)].text == "事實") index = i;
        }
        composer.ChooseCandidate(index);
        if (composer.State().composition != "事實") {
          failures += Fail("association choose", composer.State().composition, "事實");
        }
      }
    }
    {
      struct UnitCase {
        std::vector<std::string> keys;
        std::string expected;
      };
      const std::vector<UnitCase> cases = {
          {{"e", "k", "7"}, "個"},
          {{"v", "u", ";", "4"}, "項"},
          {{"w", "u", "l", "6"}, "條"},
          {{"5", "j", "/", "3"}, "種"},
      };
      for (const auto& item : cases) {
        HsiaoHua::Composer composer(&dict);
        HsiaoHua::KeyEvent literal;
        literal.key = "3";
        literal.literal = true;
        composer.HandleKey(literal);
        TypeKeys(composer, item.keys);
        if (composer.State().composition != item.expected) {
          failures += Fail("numeral unit", composer.State().composition, item.expected);
        }
        composer.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
        const auto& candidates = composer.State().candidates;
        if (candidates.empty() || candidates.front().text != item.expected) {
          failures += Fail("numeral unit candidate", candidates.empty() ? "empty" : candidates.front().text, item.expected);
        }
      }
      HsiaoHua::Composer mixed(&dict);
      TypeKeys(mixed, {"s", "u", "3"});
      HsiaoHua::KeyEvent literal;
      literal.key = "3";
      literal.literal = true;
      mixed.HandleKey(literal);
      TypeKeys(mixed, {"v", "u", ";", "4"});
      if (mixed.State().composition != "你3項") {
        failures += Fail("literal numeral unit", mixed.State().composition, "你3項");
      }
      HsiaoHua::Composer formal(&dict);
      TypeKeys(formal, {"u", " "});
      formal.HandleKey(HsiaoHua::KeyEvent{"ArrowDown"});
      int yi = -1;
      for (int i = 0; i < static_cast<int>(formal.State().candidates.size()); ++i) {
        if (formal.State().candidates[static_cast<size_t>(i)].text == "壹") yi = i;
      }
      if (yi >= 0) formal.ChooseCandidate(yi);
      TypeKeys(formal, {"v", "u", ";", "4"});
      if (formal.State().composition != "壹項") {
        failures += Fail("formal numeral unit", formal.State().composition, "壹項");
      }
    }
    {
      struct DateCase {
        std::vector<std::string> keys;
        std::string expected;
      };
      const std::vector<DateCase> cases = {
          {{"s", "u", "0", "6", "m", ",", "4", "b", "4", "g", "6", "z", "p", " "}, "年月日時分"},
          {{"s", "u", "0", "6", "m", ",", "4", "b", "4", "5", "4", "m", ",", "4", "b", "4"}, "年月日至月日"},
          {{"m", ",", "4", "b", "4", "5", "4", "m", ",", "4", "b", "4"}, "月日至月日"},
          {{"g", "6", "z", "p", "a", "u", "l", "3"}, "時分秒"},
          {{"g", "6", "-", "4", "m", ",", "4", "5", "4", "u", " ", "m", ",", "4", "j", "3", "b", "4"},
           "十二月至一月五日"},
          {{"g", "6", "-", "4", "m", ",", "4", "n", "0", "g", "6", "b", "4"}, "十二月三十日"},
          {{"n", "0", " ", "m", ",", "4", "u", " ", "b", "4"}, "三月一日"},
          {{"n", "0", " ", "g", "6", "n", "0", " ", "g", "6", "z", "p", " "}, "三時三十分"},
      };
      for (const auto& item : cases) {
        HsiaoHua::Composer composer(&dict);
        TypeKeys(composer, item.keys);
        if (composer.State().composition != item.expected) {
          failures += Fail("date time units", composer.State().composition, item.expected);
        }
      }
      HsiaoHua::Composer tenMinutes(&dict);
      TypeKeys(tenMinutes, {"g", "6", "z", "p", " "});
      if (tenMinutes.State().converted != "十分") failures += Fail("ten minutes", tenMinutes.State().converted, "十分");
      HsiaoHua::Composer diary(&dict);
      TypeKeys(diary, {"b", "4", "5", "4"});
      if (diary.State().converted != "日誌") failures += Fail("diary", diary.State().converted, "日誌");
    }
    if (failures == 0) std::cout << "native self-test passed\n";
    return failures == 0 ? 0 : 1;
  }

  HsiaoHua::Composer composer(&dict);
  for (int i = 1; i < argc; ++i) {
    HsiaoHua::KeyEvent event;
    event.key = HsiaoHua::WideToUtf8(argv[i]);
    const auto& state = composer.HandleKey(event);
    std::cout << event.key << " => " << state.composition << " | " << state.commit << "\n";
  }
  return 0;
}
