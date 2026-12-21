#include "profile.h"

#include "utf8.h"

#include <windows.h>

#include <cstdlib>
#include <fstream>
#include <sstream>

namespace wanyung {
namespace {

std::string ReadUtf8(const std::wstring& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return {};
  std::ostringstream out;
  out << in.rdbuf();
  return out.str();
}

size_t JsonArrayEnd(const std::string& json, size_t open) {
  bool inString = false;
  bool escape = false;
  for (size_t i = open + 1; i < json.size(); ++i) {
    const char ch = json[i];
    if (inString) {
      if (escape) escape = false;
      else if (ch == '\\') escape = true;
      else if (ch == '"') inString = false;
      continue;
    }
    if (ch == '"') inString = true;
    else if (ch == ']') return i;
  }
  return std::string::npos;
}

std::string JsonString(const std::string& json, const std::string& key, const std::string& fallback) {
  const std::string needle = "\"" + key + "\"";
  const auto at = json.find(needle);
  if (at == std::string::npos) return fallback;
  const auto colon = json.find(':', at + needle.size());
  const auto quote = json.find('"', colon == std::string::npos ? at : colon);
  if (quote == std::string::npos) return fallback;
  const auto end = json.find('"', quote + 1);
  if (end == std::string::npos) return fallback;
  return json.substr(quote + 1, end - quote - 1);
}

int JsonInt(const std::string& json, const std::string& key, int fallback) {
  const std::string needle = "\"" + key + "\"";
  const auto at = json.find(needle);
  if (at == std::string::npos) return fallback;
  const auto colon = json.find(':', at + needle.size());
  if (colon == std::string::npos) return fallback;
  const auto value = json.find_first_not_of(" \t\r\n", colon + 1);
  if (value == std::string::npos) return fallback;
  return std::atoi(json.c_str() + value);
}

int ClampWeight(int value, int fallback) {
  if (value < 0 || value > 100) return fallback;
  return value;
}

bool JsonBool(const std::string& json, const std::string& key, bool fallback) {
  const std::string needle = "\"" + key + "\"";
  const auto at = json.find(needle);
  if (at == std::string::npos) return fallback;
  const auto colon = json.find(':', at + needle.size());
  if (colon == std::string::npos) return fallback;
  const auto value = json.find_first_not_of(" \t\r\n", colon + 1);
  if (value == std::string::npos) return fallback;
  if (json.compare(value, 4, "true") == 0) return true;
  if (json.compare(value, 5, "false") == 0) return false;
  return fallback;
}

std::string Escape(const std::string& text) {
  std::string out;
  for (char ch : text) {
    if (ch == '"' || ch == '\\') out.push_back('\\');
    out.push_back(ch);
  }
  return out;
}

void ParseCountMap(const std::string& json, const std::string& key, std::unordered_map<std::string, int>& out) {
  const std::string needle = "\"" + key + "\"";
  const auto at = json.find(needle);
  if (at == std::string::npos) return;
  const auto open = json.find('{', at);
  const auto close = json.find('}', open == std::string::npos ? at : open);
  if (open == std::string::npos || close == std::string::npos) return;
  size_t cursor = open + 1;
  while (cursor < close) {
    const auto quote = json.find('"', cursor);
    if (quote == std::string::npos || quote >= close) break;
    const auto end = json.find('"', quote + 1);
    if (end == std::string::npos || end >= close) break;
    const std::string name = json.substr(quote + 1, end - quote - 1);
    const auto colon = json.find(':', end);
    if (colon == std::string::npos || colon >= close) break;
    out[name] = std::atoi(json.c_str() + colon + 1);
    cursor = colon + 1;
  }
}

}  // namespace

void CopyUserFileIfMissing(const std::wstring& from, const std::wstring& to) {
  if (GetFileAttributesW(to.c_str()) != INVALID_FILE_ATTRIBUTES) return;
  if (GetFileAttributesW(from.c_str()) == INVALID_FILE_ATTRIBUTES) return;
  CopyFileW(from.c_str(), to.c_str(), TRUE);
}

std::wstring UserDataDir() {
  wchar_t base[MAX_PATH] = {};
  if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH)) return {};
  std::wstring dir = std::wstring(base) + L"\\HsiaoHuaIME";
  std::wstring legacy = std::wstring(base) + L"\\wanYung";
  CreateDirectoryW(dir.c_str(), nullptr);
  const wchar_t* names[] = {L"settings.json", L"custom-phrases.json", L"habits.json", L"user-freq.json"};
  for (const wchar_t* name : names) {
    CopyUserFileIfMissing(legacy + L"\\" + name, dir + L"\\" + name);
  }
  return dir;
}

std::vector<SymbolHotkey> DefaultSymbolHotkeys() {
  return {
      {"Ctrl+,", "，"}, {"Ctrl+.", "。"}, {"Ctrl+'", "、"}, {"Ctrl+;", "；"}, {"Ctrl+/", "？"},
      {"Ctrl+L", "："}, {"Ctrl+1", "！"}, {"Ctrl+[", "「"}, {"Ctrl+]", "」"},
  };
}

void LoadSymbolHotkeys(const std::string& json, ImeSettings& settings) {
  const auto at = json.find("\"symbolHotkeys\"");
  if (at == std::string::npos) {
    settings.symbolHotkeys = DefaultSymbolHotkeys();
    const auto hotkeysAt = json.find("\"hotkeys\"");
    if (hotkeysAt == std::string::npos) return;
    const std::string hotkeys = json.substr(hotkeysAt);
    const char* keys[] = {"comma", "period", "enumeration", "semicolon", "question", "colon", "exclaim", "quoteOpen", "quoteClose"};
    for (int i = 0; i < 9; ++i) {
      const std::string chord = JsonString(hotkeys, keys[i], "");
      if (!chord.empty()) settings.symbolHotkeys[static_cast<size_t>(i)].chord = chord;
    }
    return;
  }
  settings.symbolHotkeys.clear();
  const auto open = json.find('[', at);
  const auto close = open == std::string::npos ? std::string::npos : JsonArrayEnd(json, open);
  if (open == std::string::npos || close == std::string::npos) {
    settings.symbolHotkeys = DefaultSymbolHotkeys();
    return;
  }
  size_t cursor = open;
  while (cursor < close) {
    const auto chordAt = json.find("\"chord\"", cursor);
    if (chordAt == std::string::npos || chordAt > close) break;
    const auto symbolAt = json.find("\"symbol\"", chordAt);
    if (symbolAt == std::string::npos || symbolAt > close) break;
    SymbolHotkey item;
    item.chord = JsonString(json.substr(chordAt, close - chordAt), "chord", "");
    item.symbol = JsonString(json.substr(symbolAt, close - symbolAt), "symbol", "");
    if (!item.chord.empty() && !item.symbol.empty()) settings.symbolHotkeys.push_back(item);
    cursor = symbolAt + 8;
  }
}

bool LoadSettings(ImeSettings& settings) {
  const std::string json = ReadUtf8(UserDataDir() + L"\\settings.json");
  if (json.empty()) return false;
  settings.layout = JsonString(json, "layout", settings.layout);
  settings.emoji = JsonBool(json, "emoji", settings.emoji);
  settings.rareChars = JsonBool(json, "rareChars", settings.rareChars);
  settings.candidateHabit = JsonBool(json, "candidateHabit", settings.candidateHabit);
  settings.association = JsonString(json, "association", settings.association);
  settings.associationHabit = JsonBool(json, "associationHabit", settings.associationHabit);
  settings.customHabit = JsonBool(json, "customHabit", settings.customHabit);
  settings.phraseCandidates = JsonBool(json, "phraseCandidates", settings.phraseCandidates);
  settings.suggestionEnabled = JsonBool(json, "suggestionEnabled", settings.suggestionEnabled);
  settings.inputFont = JsonString(json, "inputFont", settings.inputFont);
  if (settings.inputFont.empty()) settings.inputFont = "Microsoft JhengHei UI";
  settings.mcbWeight = ClampWeight(JsonInt(json, "mcbWeight", settings.mcbWeight), settings.mcbWeight);
  settings.mineWeight = ClampWeight(JsonInt(json, "mineWeight", settings.mineWeight), settings.mineWeight);
  const std::string symbolTable = JsonString(json, "symbolTable", settings.symbolTable);
  settings.symbolTable = symbolTable == "win11" ? "win11" : "win10";
  const auto hotkeysAt = json.find("\"hotkeys\"");
  if (hotkeysAt != std::string::npos) {
    const std::string hotkeys = json.substr(hotkeysAt);
    auto take = [&](const char* key, std::string& field) {
      const std::string value = JsonString(hotkeys, key, field);
      if (!value.empty()) field = value;
    };
    take("toggleMode", settings.hotkeys.toggleMode);
    take("openCandidates", settings.hotkeys.openCandidates);
    take("punctuationMenu", settings.hotkeys.punctuationMenu);
    take("restoreZhuyin", settings.hotkeys.restoreZhuyin);
    take("restoreAllZhuyin", settings.hotkeys.restoreAllZhuyin);
    take("fullWidth", settings.hotkeys.fullWidth);
  }
  LoadSymbolHotkeys(json, settings);
  return true;
}

bool LoadCustomPhrases(std::vector<CustomPhrase>& phrases) {
  phrases.clear();
  const std::string json = ReadUtf8(UserDataDir() + L"\\custom-phrases.json");
  size_t cursor = 0;
  while (true) {
    const auto textKey = json.find("\"text\"", cursor);
    if (textKey == std::string::npos) break;
    const auto readingKey = json.find("\"reading\"", textKey);
    if (readingKey == std::string::npos) break;
    CustomPhrase phrase;
    phrase.text = JsonString(json.substr(textKey), "text", "");
    phrase.reading = JsonString(json.substr(readingKey), "reading", "");
    if (!phrase.text.empty() && !phrase.reading.empty()) phrases.push_back(phrase);
    cursor = readingKey + 9;
  }
  return true;
}

bool LoadHabits(UserHabits& habits) {
  habits = {};
  const std::string json = ReadUtf8(UserDataDir() + L"\\habits.json");
  if (json.empty()) return false;
  ParseCountMap(json, "phrases", habits.phrases);
  ParseCountMap(json, "custom", habits.custom);
  const auto charsAt = json.find("\"chars\"");
  if (charsAt == std::string::npos) return true;
  const auto charsOpen = json.find('{', charsAt);
  if (charsOpen == std::string::npos) return true;
  size_t cursor = charsOpen + 1;
  while (cursor < json.size()) {
    const auto readingQuote = json.find('"', cursor);
    if (readingQuote == std::string::npos) break;
    const auto readingEnd = json.find('"', readingQuote + 1);
    if (readingEnd == std::string::npos) break;
    const std::string reading = json.substr(readingQuote + 1, readingEnd - readingQuote - 1);
    if (reading == "phrases" || reading == "custom") break;
    const auto open = json.find('{', readingEnd);
    const auto close = json.find('}', open == std::string::npos ? readingEnd : open);
    if (open == std::string::npos || close == std::string::npos) break;
    size_t inner = open + 1;
    while (inner < close) {
      const auto quote = json.find('"', inner);
      if (quote == std::string::npos || quote >= close) break;
      const auto end = json.find('"', quote + 1);
      if (end == std::string::npos || end >= close) break;
      const std::string text = json.substr(quote + 1, end - quote - 1);
      const auto colon = json.find(':', end);
      if (colon == std::string::npos || colon >= close) break;
      habits.chars[reading][text] = std::atoi(json.c_str() + colon + 1);
      inner = colon + 1;
    }
    cursor = close + 1;
    const auto next = json.find_first_not_of(" \t\r\n,", cursor);
    if (next == std::string::npos || json[next] == '}') break;
    cursor = next;
  }
  return true;
}

bool SaveHabits(const UserHabits& habits) {
  std::ostringstream out;
  out << "{\"chars\":{";
  bool firstReading = true;
  for (const auto& reading : habits.chars) {
    if (!firstReading) out << ',';
    firstReading = false;
    out << '"' << Escape(reading.first) << "\":{";
    bool firstText = true;
    for (const auto& item : reading.second) {
      if (!firstText) out << ',';
      firstText = false;
      out << '"' << Escape(item.first) << "\":" << item.second;
    }
    out << '}';
  }
  out << "},\"phrases\":{";
  bool first = true;
  for (const auto& item : habits.phrases) {
    if (!first) out << ',';
    first = false;
    out << '"' << Escape(item.first) << "\":" << item.second;
  }
  out << "},\"custom\":{";
  first = true;
  for (const auto& item : habits.custom) {
    if (!first) out << ',';
    first = false;
    out << '"' << Escape(item.first) << "\":" << item.second;
  }
  out << "}}";
  const std::wstring path = UserDataDir() + L"\\habits.json";
  std::ofstream file(path, std::ios::binary);
  if (!file) return false;
  const std::string text = out.str();
  file.write(text.data(), static_cast<std::streamsize>(text.size()));
  return true;
}

bool LoadUserFreq(std::unordered_map<std::string, int>& added) {
  added.clear();
  const std::string json = ReadUtf8(UserDataDir() + L"\\user-freq.json");
  if (json.empty()) return false;
  ParseCountMap(json, "added", added);
  return true;
}

bool SaveUserFreq(const std::unordered_map<std::string, int>& added) {
  std::ostringstream out;
  out << "{\"source\":\"McBopomofo phrase.occ\",\"added\":{";
  bool first = true;
  for (const auto& item : added) {
    if (item.second <= 0) continue;
    if (!first) out << ',';
    first = false;
    out << '"' << Escape(item.first) << "\":" << item.second;
  }
  out << "}}";
  const std::wstring path = UserDataDir() + L"\\user-freq.json";
  const std::wstring temp = path + L".tmp";
  {
    std::ofstream file(temp, std::ios::binary);
    if (!file) return false;
    const std::string text = out.str();
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!file) return false;
  }
  return MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) == TRUE;
}

unsigned long long UserDataStamp() {
  unsigned long long stamp = 0;
  for (const wchar_t* name : {L"\\settings.json", L"\\custom-phrases.json", L"\\habits.json", L"\\user-freq.json"}) {
    WIN32_FILE_ATTRIBUTE_DATA info {};
    if (!GetFileAttributesExW((UserDataDir() + name).c_str(), GetFileExInfoStandard, &info)) continue;
    stamp ^= (static_cast<unsigned long long>(info.ftLastWriteTime.dwHighDateTime) << 32) | info.ftLastWriteTime.dwLowDateTime;
    stamp += info.nFileSizeLow;
  }
  return stamp;
}

}  // namespace wanyung
