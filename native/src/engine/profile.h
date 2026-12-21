#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace wanyung {

struct ImeHotkeys {
  std::string toggleMode = "Shift";
  std::string openCandidates = "ArrowDown";
  std::string punctuationMenu = "`";
  std::string restoreZhuyin = "Ctrl+Backspace";
  std::string restoreAllZhuyin = "Ctrl+ArrowDown";
  std::string fullWidth = "Shift+Space";
};

struct SymbolHotkey {
  std::string chord;
  std::string symbol;
};

std::vector<SymbolHotkey> DefaultSymbolHotkeys();

struct ImeSettings {
  std::string layout = "daqian";
  bool emoji = true;
  bool rareChars = true;
  bool candidateHabit = false;
  std::string association = "forward";
  bool associationHabit = false;
  bool customHabit = false;
  bool phraseCandidates = true;
  bool suggestionEnabled = true;
  std::string inputFont = "Microsoft JhengHei UI";
  int mcbWeight = 40;
  int mineWeight = 60;
  std::string symbolTable = "win10";
  ImeHotkeys hotkeys;
  std::vector<SymbolHotkey> symbolHotkeys = DefaultSymbolHotkeys();
};

struct CustomPhrase {
  std::string text;
  std::string reading;
};

struct UserHabits {
  std::unordered_map<std::string, std::unordered_map<std::string, int>> chars;
  std::unordered_map<std::string, int> phrases;
  std::unordered_map<std::string, int> custom;
};

std::wstring UserDataDir();
bool LoadSettings(ImeSettings& settings);
bool LoadCustomPhrases(std::vector<CustomPhrase>& phrases);
bool LoadHabits(UserHabits& habits);
bool SaveHabits(const UserHabits& habits);
bool LoadUserFreq(std::unordered_map<std::string, int>& added);
bool SaveUserFreq(const std::unordered_map<std::string, int>& added);
unsigned long long UserDataStamp();

}  // namespace wanyung
