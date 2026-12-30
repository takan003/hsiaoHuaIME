#include "composer.h"

#include "layout.h"
#include "utf8.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <unordered_set>

namespace HsiaoHua {
namespace {

bool IsAsciiLetter(const std::string& key) {
  return key.size() == 1 && std::isalpha(static_cast<unsigned char>(key[0]));
}

bool IsDigit19(const std::string& key) { return key.size() == 1 && key[0] >= '1' && key[0] <= '9'; }

bool IsNumeralChar(const std::string& character) {
  if (character.size() == 1 && character[0] >= '0' && character[0] <= '9') return true;
  static const char* kNumerals[] = {"０", "１", "２", "３", "４", "５", "６", "７", "８", "９", "零", "〇", "一", "二",
                                    "三", "四", "五", "六", "七", "八", "九", "十", "百", "千", "萬", "億", "兩", "壹",
                                    "貳", "參", "肆", "伍", "陸", "柒", "捌", "玖", "拾", "佰", "仟"};
  for (const char* numeral : kNumerals) {
    if (character == numeral) return true;
  }
  return false;
}

bool StartsWithNumeral(const std::string& text) {
  const auto chars = Utf8Chars(text);
  return !chars.empty() && IsNumeralChar(chars.front());
}

// Common measure words / units that follow Arabic or Chinese numerals.
std::vector<std::string> PreferredUnitChars(const std::string& reading, bool loose) {
  if (reading.empty()) return {};
  struct UnitEntry {
    const char* reading;
    const char* chars;
  };
  static const UnitEntry kUnits[] = {
      {"ㄍㄜˋ", "個"},
      {"ㄍㄜ˙", "個"},
      {"ㄒㄧㄤˋ", "項"},
      {"ㄊㄧㄠˊ", "條"},
      {"ㄓㄨㄥˇ", "種"},
      {"ㄨㄟˋ", "位"},
      {"ㄇㄧㄥˊ", "名"},
      {"ㄐㄧㄢˋ", "件"},
      {"ㄈㄣˋ", "份"},
      {"ㄘˋ", "次"},
      {"ㄏㄨㄟˊ", "回"},
      {"ㄅㄧㄢˋ", "遍"},
      {"ㄙㄨㄟˋ", "歲"},
      {"ㄋㄧㄢˊ", "年"},
      {"ㄩㄝˋ", "月"},
      {"ㄖˋ", "日"},
      {"ㄓㄡ", "週周"},
      {"ㄈㄣ", "分"},
      {"ㄇㄧㄠˇ", "秒"},
      {"ㄩㄢˊ", "元員圓"},
      {"ㄎㄨㄞˋ", "塊"},
      {"ㄐㄧㄠˇ", "角腳"},
      {"ㄎㄜˋ", "克課刻"},
      {"ㄐㄧㄣ", "斤"},
      {"ㄔˇ", "尺"},
      {"ㄌㄧˇ", "里"},
      {"ㄕㄥ", "升聲"},
      {"ㄉㄨˋ", "度"},
      {"ㄧㄝˋ", "頁夜葉"},
      {"ㄓㄤ", "張章"},
      {"ㄓ", "支隻枝"},
      {"ㄊㄞˊ", "台臺"},
      {"ㄌㄧㄤˋ", "輛"},
      {"ㄐㄧㄚˋ", "架"},
      {"ㄊㄡˊ", "頭"},
      {"ㄆㄧˇ", "匹"},
      {"ㄕㄨㄤ", "雙"},
      {"ㄉㄨㄟˋ", "對隊"},
      {"ㄗㄨˇ", "組"},
      {"ㄆㄧ", "批"},
      {"ㄒㄧㄤ", "箱鄉"},
      {"ㄏㄜˊ", "盒"},
      {"ㄅㄠ", "包"},
      {"ㄉㄞˋ", "袋"},
      {"ㄆㄧㄥˊ", "瓶"},
      {"ㄅㄟ", "杯"},
      {"ㄨㄢˇ", "碗晚"},
      {"ㄆㄢˊ", "盤"},
      {"ㄘㄢ", "餐"},
      {"ㄉㄠˋ", "道"},
      {"ㄊㄧˊ", "題"},
      {"ㄐㄧㄝˊ", "節"},
      {"ㄉㄨㄢˋ", "段"},
      {"ㄐㄩˋ", "句"},
      {"ㄗˋ", "字"},
      {"ㄏㄤˊ", "行"},
      {"ㄌㄧㄝˋ", "列"},
      {"ㄆㄞˊ", "排"},
      {"ㄏㄠˋ", "號"},
      {"ㄌㄡˊ", "樓"},
      {"ㄘㄥˊ", "層"},
      {"ㄐㄧㄢ", "間"},
      {"ㄏㄨˋ", "戶"},
      {"ㄐㄧㄚ", "家"},
      {"ㄙㄨㄛˇ", "所"},
      {"ㄙㄠ", "艘"},
      {"ㄅㄢ", "班"},
      {"ㄔㄤˇ", "場廠"},
      {"ㄐㄩˊ", "局"},
      {"ㄌㄨㄣˊ", "輪"},
      {"ㄆㄞ", "拍"},
      {"ㄈㄚ", "發"},
      {"ㄇㄟˊ", "枚"},
      {"ㄎㄜ", "顆棵科"},
      {"ㄌㄧˋ", "粒例"},
      {"ㄆㄧㄢˋ", "片"},
      {"ㄍㄣ", "根"},
      {"ㄅㄚˇ", "把"},
      {"ㄇㄧㄢˋ", "面"},
      {"ㄕㄢˋ", "扇"},
      {"ㄈㄨˊ", "幅"},
      {"ㄈㄨˋ", "副"},
      {"ㄊㄠˋ", "套"},
      {"ㄑㄩㄣˊ", "群"},
      {"ㄉㄨㄟ", "堆"},
      {"ㄔㄨㄢˋ", "串"},
      {"ㄕㄨˋ", "束"},
      {"ㄐㄩㄢˇ", "捲"},
      {"ㄎㄨㄣˇ", "捆"},
      {"ㄓㄣˋ", "陣鎮"},
      {"ㄈㄢ", "番"},
      {"ㄊㄤˋ", "趟"},
      {"ㄗㄠ", "遭"},
      {"ㄒㄧㄚˋ", "下"},
      {"ㄑㄩㄢˊ", "拳"},
      {"ㄉㄠ", "刀"},
      {"ㄓㄣ", "針"},
      {"ㄒㄧㄢˋ", "線縣"},
      {"ㄉㄧ", "滴"},
      {"ㄎㄡˇ", "口"},
      {"ㄖㄣˊ", "人"},
      {"ㄌㄧㄢˊ", "連"},
      {"ㄧㄥˊ", "營"},
      {"ㄕ", "師"},
      {"ㄌㄩˇ", "旅"},
      {"ㄊㄨㄢˊ", "團"},
      {"ㄐㄩㄣ", "軍"},
      {"ㄕㄥˇ", "省"},
      {"ㄕˋ", "市式室"},
      {"ㄑㄩ", "區"},
      {"ㄘㄨㄣ", "村"},
      {"ㄌㄧㄣˊ", "鄰"},
      {"ㄍㄨㄢˇ", "館"},
      {"ㄉㄧㄢˋ", "店"},
      {"ㄒㄧㄠˋ", "校"},
      {"ㄒㄧˋ", "系"},
      {"ㄐㄧㄝˋ", "屆"},
      {"ㄑㄧˊ", "期"},
      {"ㄖㄣˋ", "任"},
      {"ㄉㄧㄢˇ", "點"},
      {"ㄐㄧˊ", "級"},
      {"ㄉㄥˇ", "等"},
      {"ㄌㄟˋ", "類"},
      {"ㄎㄨㄢˇ", "款"},
      {"ㄒㄧㄥˊ", "型"},
      {"ㄧㄤˋ", "樣"},
      {"ㄇㄨˋ", "目"},
      {"ㄗㄜˊ", "則"},
      {"ㄢˋ", "案"},
      {"ㄨㄣˋ", "問"},
      {"ㄇㄚˇ", "碼"},
      {"ㄆㄧㄢ", "篇"},
      {"ㄌㄢˊ", "欄"},
      {"ㄍㄜˊ", "格"},
  };
  for (const auto& entry : kUnits) {
    if (reading == entry.reading) return Utf8Chars(entry.chars);
  }
  if (!loose && HasTone(reading)) return {};
  const std::string base = StripTone(reading);
  std::vector<std::string> result;
  for (const auto& entry : kUnits) {
    if (StripTone(entry.reading) != base) continue;
    for (const auto& character : Utf8Chars(entry.chars)) {
      if (std::find(result.begin(), result.end(), character) == result.end()) result.push_back(character);
    }
  }
  return result;
}

const char* DateUnitChar(const std::string& reading) {
  struct Entry {
    const char* reading;
    const char* character;
  };
  static const Entry kUnits[] = {
      {"ㄋㄧㄢˊ", "年"}, {"ㄩㄝˋ", "月"}, {"ㄖˋ", "日"}, {"ㄈㄣ", "分"}, {"ㄇㄧㄠˇ", "秒"},
      {"ㄓˋ", "至"},   {"ㄉㄧㄢˇ", "點"}, {"ㄏㄠˋ", "號"}, {"ㄎㄜˋ", "刻"},
  };
  for (const auto& entry : kUnits) {
    if (reading == entry.reading) return entry.character;
  }
  return nullptr;
}

const char* DateNumeralChar(const std::string& reading) {
  struct Entry {
    const char* reading;
    const char* character;
  };
  static const Entry kNumerals[] = {
      {"ㄧ", "一"},       {"ㄦˋ", "二"},     {"ㄙㄢ", "三"},     {"ㄙˋ", "四"},     {"ㄨˇ", "五"},
      {"ㄌㄧㄡˋ", "六"}, {"ㄑㄧ", "七"},     {"ㄅㄚ", "八"},     {"ㄐㄧㄡˇ", "九"}, {"ㄅㄞˇ", "百"},
      {"ㄑㄧㄢ", "千"},   {"ㄨㄢˋ", "萬"},   {"ㄧˋ", "億"},      {"ㄌㄧㄥˊ", "〇"}, {"ㄌㄧㄤˇ", "兩"},
  };
  for (const auto& entry : kNumerals) {
    if (reading == entry.reading) return entry.character;
  }
  return nullptr;
}

bool IsDateDigitText(const std::string& text) {
  const auto chars = Utf8Chars(text);
  if (chars.empty()) return false;
  for (const auto& character : chars) {
    if (character.size() == 1 && character[0] >= '0' && character[0] <= '9') continue;
    if (character == "０" || character == "１" || character == "２" || character == "３" || character == "４" ||
        character == "５" || character == "６" || character == "７" || character == "８" || character == "９") {
      continue;
    }
    return false;
  }
  return true;
}

bool IsReadingCandidate(const std::string& text) {
  const auto chars = Utf8Chars(text);
  if (chars.empty()) return false;
  for (const auto& character : chars) {
    const unsigned char lead = static_cast<unsigned char>(character[0]);
    const bool bopomofo = character.size() == 3 && lead == 0xE3 &&
                          (static_cast<unsigned char>(character[1]) == 0x84 || static_cast<unsigned char>(character[1]) == 0x85);
    const bool tone = character == "ˊ" || character == "ˇ" || character == "ˋ" || character == "˙" || character == "ˉ";
    if (!bopomofo && !tone) return false;
  }
  return true;
}

std::string NormalizeChord(std::string chord);

std::string ChordOf(const KeyEvent& event) {
  std::string chord;
  if (event.ctrl) chord += "Ctrl+";
  if (event.shift) chord += "Shift+";
  if (event.alt) chord += "Alt+";
  std::string key = event.key == " " ? "Space" : event.key;
  if (key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z') key[0] = static_cast<char>(key[0] - 'A' + 'a');
  chord += key;
  return NormalizeChord(chord);
}

std::string UnshiftKey(const std::string& key) {
  if (key.size() != 1) return key;
  switch (key[0]) {
    case '!': return "1";
    case '@': return "2";
    case '#': return "3";
    case '$': return "4";
    case '%': return "5";
    case '^': return "6";
    case '&': return "7";
    case '*': return "8";
    case '(': return "9";
    case ')': return "0";
    case '_': return "-";
    case '+': return "=";
    case '{': return "[";
    case '}': return "]";
    case '|': return "\\";
    case ':': return ";";
    case '"': return "'";
    case '<': return ",";
    case '>': return ".";
    case '?': return "/";
    case '~': return "`";
    default: return key;
  }
}

bool HasShiftModifier(const std::string& mods) {
  size_t start = 0;
  while (start <= mods.size()) {
    const auto next = mods.find('+', start);
    const std::string part = mods.substr(start, next == std::string::npos ? std::string::npos : next - start);
    if (part == "Shift") return true;
    if (next == std::string::npos) break;
    start = next + 1;
  }
  return false;
}

std::string NormalizeChord(std::string chord) {
  const auto plus = chord.find_last_of('+');
  if (plus == std::string::npos) {
    if (chord.size() == 1 && chord[0] >= 'A' && chord[0] <= 'Z') chord[0] = static_cast<char>(chord[0] - 'A' + 'a');
    return chord;
  }
  std::string key = chord.substr(plus + 1);
  if (key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z') key[0] = static_cast<char>(key[0] - 'A' + 'a');
  const std::string mods = chord.substr(0, plus);
  if (HasShiftModifier(mods)) key = UnshiftKey(key);
  return mods + "+" + key;
}

std::string PunctuationForChord(const ImeSettings& settings, const std::string& chord) {
  for (const SymbolHotkey& item : settings.symbolHotkeys) {
    if (NormalizeChord(item.chord) == chord) return item.symbol;
  }
  return {};
}

std::string ToFullWidth(const std::string& text, bool enabled) {
  if (!enabled) return text;
  std::string out;
  for (unsigned char ch : text) {
    if (ch == ' ') {
      out += "\xE3\x80\x80";
    } else if (ch >= 0x21 && ch <= 0x7e) {
      const unsigned int wide = 0xFF00 + (ch - 0x20);
      out.push_back(static_cast<char>(0xE0 | ((wide >> 12) & 0x0F)));
      out.push_back(static_cast<char>(0x80 | ((wide >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (wide & 0x3F)));
    } else {
      out.push_back(static_cast<char>(ch));
    }
  }
  return out;
}

bool MatchesActionHotkey(const ImeSettings& settings, const std::string& chord) {
  const ImeHotkeys& hotkeys = settings.hotkeys;
  return NormalizeChord(hotkeys.fullWidth) == chord || NormalizeChord(hotkeys.restoreZhuyin) == chord ||
         NormalizeChord(hotkeys.restoreAllZhuyin) == chord || NormalizeChord(hotkeys.punctuationMenu) == chord ||
         NormalizeChord(hotkeys.openCandidates) == chord ||
         (NormalizeChord(hotkeys.toggleMode) != "Shift" && NormalizeChord(hotkeys.toggleMode) == chord) ||
         !PunctuationForChord(settings, chord).empty();
}

std::string FirstHanOrSelf(const std::vector<std::string>& options, const std::string& fallback) {
  for (const auto& text : options) {
    if (IsHanChar(text)) return text;
  }
  return fallback;
}

SyllableBuilder BuilderFromReading(const std::string& reading) {
  SyllableBuilder builder;
  for (const auto& symbol : Utf8Chars(reading)) builder.Accept(symbol);
  return builder;
}

}  // namespace

Composer::Composer(Dictionary* dict) : dict_(dict) { Refresh(); }

const ComposerState& Composer::HandleKeyUp(const KeyEvent& event) {
  dict_->ReloadUserData();
  lastCommit_.clear();
  if (event.key == "Shift") {
    const bool tapped = shiftArmed_;
    shiftArmed_ = false;
    shiftHeld_ = false;
    if (tapped && NormalizeChord(dict_->Settings().hotkeys.toggleMode) == "Shift") ToggleMode();
  }
  if (event.key == "Control") {
    ctrlArmed_ = false;
    ctrlHeld_ = false;
  }
  Refresh();
  return state_;
}

const ComposerState& Composer::HandleKey(const KeyEvent& event) {
  dict_->ReloadUserData();
  lastCommit_.clear();
  const std::string& key = event.key;

  if (key == "Shift") {
    if (!shiftHeld_) {
      shiftHeld_ = true;
      shiftArmed_ = true;
    }
    Refresh();
    return state_;
  }
  shiftArmed_ = false;

  if (key == "Control") {
    if (!ctrlHeld_) {
      ctrlHeld_ = true;
      ctrlArmed_ = true;
    }
    Refresh();
    return state_;
  }
  ctrlArmed_ = false;

  if (event.meta || event.alt) {
    Refresh();
    return state_;
  }

  const std::string chord = ChordOf(event);
  const ImeHotkeys& hotkeys = dict_->Settings().hotkeys;
  if (NormalizeChord(hotkeys.fullWidth) == chord) {
    fullWidth_ = !fullWidth_;
    Refresh();
    return state_;
  }
  if (NormalizeChord(hotkeys.toggleMode) != "Shift" && NormalizeChord(hotkeys.toggleMode) == chord) {
    ToggleMode();
    Refresh();
    return state_;
  }
  if (NormalizeChord(hotkeys.restoreZhuyin) == chord) {
    if (IsComposing()) Backspace(true);
    Refresh();
    return state_;
  }
  if (NormalizeChord(hotkeys.restoreAllZhuyin) == chord) {
    if (IsComposing()) RestoreAllReadings();
    Refresh();
    return state_;
  }
  if (const std::string punct = PunctuationForChord(dict_->Settings(), chord); !punct.empty()) {
    InsertOrCommit(punct);
    Refresh();
    return state_;
  }
  if (event.ctrl) {
    Refresh();
    return state_;
  }

  if (mode_ == "en") {
    if (!IsComposing()) {
      if (key.size() == 1) CommitText(key);
      Refresh();
      return state_;
    }
    if (punctuationOpen_ || candidatesOpen_) {
      if (HandleCandidateKeys(key)) {
        Refresh();
        return state_;
      }
    }
    if (key == "Escape") {
      ResetComposition();
      return state_;
    }
    if (key == "Backspace") {
      Backspace(false);
      Refresh();
      return state_;
    }
    if (key == "Delete") {
      DeleteForward();
      Refresh();
      return state_;
    }
    if (key == "Enter") {
      CommitComposition(true);
      Refresh();
      return state_;
    }
      if (chord == NormalizeChord(hotkeys.openCandidates) || key == "PageDown") {
      OpenCandidates();
      Refresh();
      return state_;
    }
    if (key == "ArrowUp" || key == "PageUp") {
      if (candidatesOpen_) MoveCandidate(-1);
      else if (key == "ArrowUp") OpenAssociations();
      Refresh();
      return state_;
    }
    if (key == "ArrowLeft") {
      MoveCursor(-1);
      Refresh();
      return state_;
    }
    if (key == "ArrowRight") {
      MoveCursor(1);
      Refresh();
      return state_;
    }
    if (key == "Home") {
      MoveCursorTo(0);
      Refresh();
      return state_;
    }
    if (key == "End") {
      MoveCursorTo(static_cast<int>(slots_.size()));
      Refresh();
      return state_;
    }
    if (key.size() == 1) InsertLiteral(key);
    Refresh();
    return state_;
  }

  if (event.shift && IsAsciiLetter(key)) {
    InsertOrCommit(key);
    Refresh();
    return state_;
  }

  if (punctuationOpen_ || candidatesOpen_) {
    if (HandleCandidateKeys(key)) {
      Refresh();
      return state_;
    }
  }

  if (key == "Escape") {
    ResetComposition();
    Refresh();
    return state_;
  }
  if (key == "Backspace") {
    Backspace(false);
    Refresh();
    return state_;
  }
  if (key == "Delete") {
    DeleteForward();
    Refresh();
    return state_;
  }
  if (key == "Enter") {
    CommitComposition(true);
    Refresh();
    return state_;
  }
  if (key == " ") {
    HandleSpace();
    Refresh();
    return state_;
  }
  if (chord == NormalizeChord(hotkeys.openCandidates) || key == "PageDown") {
    OpenCandidates();
    Refresh();
    return state_;
  }
  if (key == "ArrowUp" || key == "PageUp") {
    if (candidatesOpen_) MoveCandidate(-1);
    else if (key == "ArrowUp") OpenAssociations();
    Refresh();
    return state_;
  }
  if (key == "ArrowLeft") {
    MoveCursor(-1);
    Refresh();
    return state_;
  }
  if (key == "ArrowRight") {
    MoveCursor(1);
    Refresh();
    return state_;
  }
  if (key == "Home") {
    MoveCursorTo(0);
    Refresh();
    return state_;
  }
  if (key == "End") {
    MoveCursorTo(static_cast<int>(slots_.size()));
    Refresh();
    return state_;
  }
  if (chord == NormalizeChord(hotkeys.punctuationMenu)) {
    OpenPunctuation();
    Refresh();
    return state_;
  }
  if (candidatesOpen_ && IsDigit19(key)) {
    const int pageStart = (candidateIndex_ / kCandidatePageSize) * kCandidatePageSize;
    ChooseCandidate(pageStart + (key[0] - '1'));
    Refresh();
    return state_;
  }

  if (!event.literal) {
    if (const char* mapped = MapLayout(dict_->Settings().layout, key, current_)) {
      if (IsBopomofo(mapped)) {
        const std::string symbol = mapped;
        if ((symbol == "ˊ" || symbol == "ˇ" || symbol == "ˋ" || symbol == "˙") && current_.Empty()) InsertOrCommit(symbol);
        else InputSymbol(symbol);
        Refresh();
        return state_;
      }
    }
  }

  if (key.size() == 1) InsertOrCommit(key);
  Refresh();
  return state_;
}

bool Composer::Consumes(const KeyEvent& event) const {
  const std::string& key = event.key;
  if ((key == "Home" || key == "End") && IsComposing()) return true;
  if (event.meta || event.alt) return false;
  if (key == "Shift") return false;
  const std::string chord = ChordOf(event);
  if (MatchesActionHotkey(dict_->Settings(), chord)) {
    if (NormalizeChord(dict_->Settings().hotkeys.restoreZhuyin) == chord) return IsComposing();
    if (NormalizeChord(dict_->Settings().hotkeys.restoreAllZhuyin) == chord) return IsComposing();
    if (NormalizeChord(dict_->Settings().hotkeys.openCandidates) == chord) {
      return IsComposing() || candidatesOpen_ || punctuationOpen_;
    }
    return true;
  }
  if (event.ctrl) return false;
  if (mode_ == "en") {
    if (!IsComposing()) return fullWidth_ && (key.size() == 1 || key == " ");
    if (punctuationOpen_ || candidatesOpen_) return true;
    return key == "Escape" || key == "Backspace" || key == "Delete" || key == "Enter" || key == " " || key == "ArrowDown" ||
           key == "ArrowUp" || key == "ArrowLeft" || key == "ArrowRight" || key == "PageDown" || key == "PageUp" ||
           key.size() == 1;
  }
  if (event.shift && IsAsciiLetter(key)) return true;
  if (punctuationOpen_ || candidatesOpen_) return true;
  if (chord == NormalizeChord(dict_->Settings().hotkeys.punctuationMenu)) return true;
  if (MapLayout(dict_->Settings().layout, key, current_) && IsBopomofo(MapLayout(dict_->Settings().layout, key, current_))) {
    return true;
  }
  if (!IsComposing()) return false;
  return key == "Escape" || key == "Backspace" || key == "Delete" || key == "Enter" || key == " " || key == "ArrowDown" ||
         key == "ArrowUp" || key == "ArrowLeft" || key == "ArrowRight" || key == "PageDown" || key == "PageUp" ||
         key.size() == 1;
}

void Composer::ChooseCandidate(int index) {
  dict_->ReloadUserData();
  if (index < 0 || index >= static_cast<int>(candidates_.size())) return;
  const Candidate chosen = candidates_[static_cast<size_t>(index)];
  if (associationOpen_) {
    ApplyAssociation(chosen);
    Refresh();
    return;
  }
  if (punctuationOpen_) {
    punctuationOpen_ = false;
    candidatesOpen_ = false;
    candidates_.clear();
    InsertOrCommit(chosen.text);
    Refresh();
    return;
  }

  const bool readingChoice = IsReadingCandidate(chosen.text);

  const int start = chosen.start >= 0 ? chosen.start : TargetIndex();
  int span = 0;
  for (const auto& part : chosen.reading) {
    if (part == ' ') continue;
  }
  {
    std::string current;
    for (char ch : chosen.reading) {
      if (ch == ' ') {
        if (!current.empty()) {
          span += 1;
          current.clear();
        }
      } else {
        current.push_back(ch);
      }
    }
    if (!current.empty()) span += 1;
  }
  if (span < 1) span = 1;
  const int end = std::min(static_cast<int>(slots_.size()), start + span);
  const auto chars = Utf8Chars(chosen.text);
  const bool splitAcrossSlots = static_cast<int>(chars.size()) == end - start && IsHanOnly(chosen.text);

  if (!splitAcrossSlots) {
    slots_[static_cast<size_t>(start)].text = chosen.text;
    slots_[static_cast<size_t>(start)].locked = true;
    slots_[static_cast<size_t>(start)].fromPhrase = chars.size() > 1;
    if (readingChoice) slots_[static_cast<size_t>(start)].literal = true;
    if (end > start + 1) slots_.erase(slots_.begin() + start + 1, slots_.begin() + end);
    if (!readingChoice) {
      dict_->Learn(chosen.text);
      dict_->Remember(chosen.reading, chosen.text);
    }
    candidatesOpen_ = false;
    candidates_.clear();
    ConvertUnlocked();
    caret_ = std::min(static_cast<int>(slots_.size()), start + 1);
    cursor_ = TargetIndex();
    Refresh();
    return;
  }

  for (int i = start; i < end; ++i) {
    slots_[static_cast<size_t>(i)].text = chars[static_cast<size_t>(i - start)];
    slots_[static_cast<size_t>(i)].locked = true;
    if (chars.size() > 1) slots_[static_cast<size_t>(i)].fromPhrase = true;
  }
  dict_->Learn(chosen.text);
  dict_->Remember(chosen.reading, chosen.text);
  candidatesOpen_ = false;
  candidates_.clear();
  ConvertUnlocked();
  caret_ = std::min(static_cast<int>(slots_.size()), end);
  cursor_ = TargetIndex();
  Refresh();
}

void Composer::ToggleMode() {
  lastCommit_.clear();
  if (!current_.Empty()) FinalizeCurrent(true);
  CloseCandidates();
  mode_ = mode_ == "zh" ? "en" : "zh";
  Refresh();
}

void Composer::ResetComposition() {
  slots_.clear();
  current_.Clear();
  cursor_ = 0;
  caret_ = 0;
  CloseCandidates();
  Refresh();
}

void Composer::Refresh() {
  std::string converted;
  std::string before;
  std::string after;
  for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
    converted += slots_[static_cast<size_t>(i)].text;
    if (i < caret_) before += slots_[static_cast<size_t>(i)].text;
    else after += slots_[static_cast<size_t>(i)].text;
  }
  state_.mode = mode_;
  state_.composing = !slots_.empty() || !current_.Empty() || punctuationOpen_;
  state_.preedit = current_.Empty() ? "" : DisplayReading(current_.Reading());
  state_.converted = converted;
  state_.composition = before + state_.preedit + after;
  state_.caret = static_cast<int>(Utf8Chars(before).size() + Utf8Chars(state_.preedit).size());
  state_.targetIndex = TargetIndex();
  state_.targetText = slots_.empty() ? "" : slots_[static_cast<size_t>(state_.targetIndex)].text;
  int targetOffset = 0;
  for (int i = 0; i < state_.targetIndex; ++i) targetOffset += static_cast<int>(Utf8Chars(slots_[static_cast<size_t>(i)].text).size());
  if (caret_ <= state_.targetIndex) targetOffset += static_cast<int>(Utf8Chars(state_.preedit).size());
  state_.targetOffset = targetOffset;
  state_.candidates = candidates_;
  state_.candidateIndex = candidateIndex_;
  state_.candidatesOpen = candidatesOpen_ || punctuationOpen_;
  state_.commit = lastCommit_;
  state_.fullWidth = fullWidth_;
}

bool Composer::HandleCandidateKeys(const std::string& key) {
  if (key == "Escape") {
    CloseCandidates();
    return true;
  }
  if (key == "ArrowRight") {
    MoveCandidatePage(1);
    return true;
  }
  if (key == "ArrowLeft") {
    MoveCandidatePage(-1);
    return true;
  }
  if (key == "ArrowDown") {
    MoveCandidateOnPage(1);
    return true;
  }
  if (key == "ArrowUp") {
    MoveCandidateOnPage(-1);
    return true;
  }
  if (key == " " || key == "PageDown") {
    MoveCandidatePage(1);
    return true;
  }
  if (key == "PageUp") {
    MoveCandidatePage(-1);
    return true;
  }
  if (key == "Enter") {
    ChooseCandidate(candidateIndex_);
    return true;
  }
  if (IsDigit19(key)) {
    const int pageStart = (candidateIndex_ / kCandidatePageSize) * kCandidatePageSize;
    ChooseCandidate(pageStart + (key[0] - '1'));
    return true;
  }
  if (punctuationOpen_) return true;
  CloseCandidates();
  return false;
}

void Composer::InputSymbol(const std::string& symbol) {
  if (current_.CanAccept(symbol)) {
    current_.Accept(symbol);
    if (dict_->Settings().layout == "hsu") RewriteHsu(current_);
    if (current_.Complete()) FinalizeCurrent(false);
    else CloseCandidates();
    return;
  }
  if (!current_.Empty()) FinalizeCurrent(true);
  if (current_.CanAccept(symbol)) {
    current_.Accept(symbol);
    if (dict_->Settings().layout == "hsu") RewriteHsu(current_);
    if (current_.Complete()) FinalizeCurrent(false);
  }
}

void Composer::HandleSpace() {
  if (!current_.Empty()) {
    if (current_.tone.empty()) current_.tone = "ˉ";
    if (dict_->Settings().layout == "hsu") RewriteHsu(current_);
    FinalizeCurrent(false);
    return;
  }
  if (!slots_.empty()) {
    CommitComposition(true);
    return;
  }
  CommitText(" ");
}

void Composer::FinalizeCurrent(bool loose) {
  if (current_.Empty()) return;
  Slot slot;
  slot.builder = current_.Clone();
  slot.text = slot.builder.Reading();
  slot.locked = false;
  slot.loose = loose && !slot.builder.Complete();
  slots_.insert(slots_.begin() + caret_, slot);
  caret_ += 1;
  current_.Clear();
  cursor_ = TargetIndex();
  ConvertUnlocked();
  CloseCandidates();
}

void Composer::ConvertUnlocked() {
  if (slots_.empty()) return;
  std::vector<Slot> original = slots_;
  std::vector<Slot> rebuilt;
  std::string preceding;
  {
    const auto tail = Utf8Chars(committedTail_);
    if (!tail.empty()) preceding = tail.back();
  }
  size_t index = 0;
  while (index < original.size()) {
    if (original[index].literal) {
      rebuilt.push_back(original[index]);
      const auto literalChars = Utf8Chars(original[index].text);
      if (!literalChars.empty()) preceding = literalChars.back();
      index += 1;
      continue;
    }
    size_t end = index;
    while (end < original.size() && !original[end].literal) end += 1;
    slots_.assign(original.begin() + static_cast<long>(index), original.begin() + static_cast<long>(end));
    ConvertRange(preceding);
    if (!slots_.empty()) {
      const auto convertedChars = Utf8Chars(slots_.back().text);
      if (!convertedChars.empty()) preceding = convertedChars.back();
    }
    rebuilt.insert(rebuilt.end(), slots_.begin(), slots_.end());
    index = end;
  }
  slots_ = std::move(rebuilt);
  ApplyDateTimeUnits();
  ApplyParticleContext();
  ApplyOrdinalDi();
}

double Composer::ContextScore(const std::string& prev, const std::string& text, int end,
                              const std::vector<std::string>& readings, bool loose) const {
  const std::string& mode = dict_->Settings().association;
  if (mode == "off") return 0;
  const double forward = dict_->SequenceScore(prev, text, readings, loose);
  const auto chars = Utf8Chars(text);
  std::string next;
  for (int i = end; i < static_cast<int>(slots_.size()) && next.empty(); ++i) {
    const auto following = Utf8Chars(slots_[static_cast<size_t>(i)].text);
    if (!following.empty() && IsHanChar(following.front())) next = following.front();
  }
  double backward = 0;
  for (size_t i = 0; i < chars.size(); ++i) {
    const std::string after = i + 1 < chars.size() ? chars[i + 1] : next;
    const std::string afterReading = i + 1 < chars.size() && i + 1 < readings.size() ? readings[i + 1] : "";
    if (!after.empty()) backward += dict_->CharLogProbFor(chars[i], after, afterReading, loose);
  }
  if (mode == "forward") return forward;
  if (mode == "backward") return backward;
  if (mode == "forward-then-backward") return forward + 0.35 * backward;
  return backward + 0.35 * forward;
}

void Composer::ConvertRange(const std::string& precedingChar) {
  const int n = static_cast<int>(slots_.size());
  if (n == 0) return;
  int freezeEnd = -1;
  for (int i = 0; i < n; ++i) {
    if (slots_[static_cast<size_t>(i)].locked) freezeEnd = i;
  }
  // Only user-locked syllables are frozen. Phrase choice is decided by dictionary
  // frequency + length bonus each time (好意→好意思, 常用詞→常用詞語).
  auto hardFrozen = [&](int index) {
    return index <= freezeEnd || slots_[static_cast<size_t>(index)].locked;
  };
  std::unordered_map<int, std::string> correlative;
  struct CorrelativeDefinition {
    const char* reading;
    const char* base;
    const char* character;
  };
  const CorrelativeDefinition definitions[] = {
      {"ㄩㄝˋ", "ㄩㄝ", "越"},
      {"ㄩˋ", "ㄩ", "愈"},
  };
  for (const auto& definition : definitions) {
    std::vector<int> positions;
    for (int i = 0; i < n; ++i) {
      const Slot& slot = slots_[static_cast<size_t>(i)];
      if (slot.literal || slot.builder.Reading().empty()) continue;
      const std::string reading = slot.builder.Reading();
      if (reading == definition.reading || (slot.loose && StripTone(reading) == definition.base)) {
        positions.push_back(i);
      }
    }
    for (size_t a = 0; a < positions.size(); ++a) {
      const int start = positions[a];
      const Slot& first = slots_[static_cast<size_t>(start)];
      const auto chars = dict_->LookupChars(first.builder.Reading(), first.loose);
      if (std::find(chars.begin(), chars.end(), definition.character) == chars.end()) continue;
      for (size_t b = a + 1; b < positions.size(); ++b) {
        const int end = positions[b];
        const int gap = end - start - 1;
        if (gap < 1) continue;
        if (gap > 6) break;
        if (end >= n - 1) continue;
        correlative[start] = definition.character;
        correlative[end] = definition.character;
        break;
      }
    }
  }

  std::vector<bool> phraseCovered(static_cast<size_t>(n), false);
  for (int start = 0; start < n; ++start) {
    if (hardFrozen(start) || slots_[static_cast<size_t>(start)].literal) continue;
    std::vector<std::string> readings;
    bool loose = false;
    for (int len = 1; len <= std::min(6, n - start); ++len) {
      const Slot& slot = slots_[static_cast<size_t>(start + len - 1)];
      if (slot.literal || hardFrozen(start + len - 1)) break;
      readings.push_back(slot.builder.Reading());
      loose = loose || slot.loose;
      if (len < 2) continue;
      bool forced = false;
      for (int offset = 0; offset < len; ++offset) {
        if (correlative.find(start + offset) != correlative.end()) forced = true;
      }
      if (forced) continue;
      const auto phraseOptions = dict_->CandidatesFor(readings, loose);
      bool hasPhrase = false;
      for (const auto& item : phraseOptions) {
        if (static_cast<int>(Utf8Chars(item.text).size()) == len && IsHanOnly(item.text) && !dict_->IsRare(item.text)) {
          hasPhrase = true;
          break;
        }
      }
      if (hasPhrase) {
        for (int offset = 0; offset < len; ++offset) phraseCovered[static_cast<size_t>(start + offset)] = true;
      }
    }
  }

  struct PathState {
    double score = 0;
    int prevPos = -1;
    std::string prevChar;
    std::string text;
    std::string lastChar;
  };

  std::vector<std::unordered_map<std::string, PathState>> states(static_cast<size_t>(n + 1));
  states[0][""] = PathState{};

  auto remember = [&](int pos, const PathState& state) {
    auto& bucket = states[static_cast<size_t>(pos)];
    const auto current = bucket.find(state.lastChar);
    if (current == bucket.end() || state.score > current->second.score) bucket[state.lastChar] = state;
    if (bucket.size() > 16) {
      std::vector<PathState> kept;
      kept.reserve(bucket.size());
      for (const auto& item : bucket) kept.push_back(item.second);
      std::sort(kept.begin(), kept.end(), [](const PathState& a, const PathState& b) { return a.score > b.score; });
      kept.resize(16);
      bucket.clear();
      for (const auto& item : kept) bucket[item.lastChar] = item;
    }
  };

  for (int i = 0; i < n; ++i) {
    std::vector<PathState> incoming;
    incoming.reserve(states[static_cast<size_t>(i)].size());
    for (const auto& item : states[static_cast<size_t>(i)]) incoming.push_back(item.second);
    if (incoming.empty()) continue;
    const Slot& currentSlot = slots_[static_cast<size_t>(i)];
    const bool startsPhrase = phraseCovered[static_cast<size_t>(i)];

    for (const auto& state : incoming) {
      if (hardFrozen(i)) {
        const auto chars = Utf8Chars(currentSlot.text);
        PathState next;
        const std::vector<std::string> frozenReadings =
            currentSlot.builder.Reading().empty() ? std::vector<std::string>{} : std::vector<std::string>{currentSlot.builder.Reading()};
        next.score = state.score + 50 + ContextScore(state.lastChar, currentSlot.text, i + 1, frozenReadings, currentSlot.loose);
        next.prevPos = i;
        next.prevChar = state.lastChar;
        next.text = currentSlot.text;
        next.lastChar = chars.empty() ? state.lastChar : chars.back();
        remember(i + 1, next);
        continue;
      }

      for (int len = 1; len <= std::min(6, n - i); ++len) {
        bool hardBlocked = false;
        bool loose = false;
        std::vector<std::string> readings;
        for (int offset = 0; offset < len; ++offset) {
          const Slot& slot = slots_[static_cast<size_t>(i + offset)];
          if (hardFrozen(i + offset)) hardBlocked = true;
          loose = loose || slot.loose;
          readings.push_back(slot.builder.Reading());
        }
        if (hardBlocked) break;
        bool containsForced = false;
        for (int offset = 0; offset < len; ++offset) {
          if (correlative.find(i + offset) != correlative.end()) containsForced = true;
        }
        if (containsForced && (len != 1 || correlative.find(i) == correlative.end())) continue;

        std::vector<std::string> texts;
        std::vector<std::string> dictionaryTexts;
        const auto allOptions = dict_->CandidatesFor(readings, loose);
        for (const auto& item : allOptions) {
          if (static_cast<int>(Utf8Chars(item.text).size()) == len && IsHanOnly(item.text) && !dict_->IsRare(item.text)) {
            texts.push_back(item.text);
            dictionaryTexts.push_back(item.text);
          }
          if (texts.size() >= 12) break;
        }
        if (texts.empty()) {
          for (const auto& item : allOptions) {
            if (static_cast<int>(Utf8Chars(item.text).size()) == len && IsHanOnly(item.text)) {
              texts.push_back(item.text);
              dictionaryTexts.push_back(item.text);
            }
            if (texts.size() >= 12) break;
          }
        }
        const auto forced = len == 1 ? correlative.find(i) : correlative.end();
        if (forced != correlative.end()) {
          texts.clear();
          dictionaryTexts.clear();
          texts.push_back(forced->second);
          dictionaryTexts.push_back(forced->second);
        } else if (texts.empty() && len == 1) {
          std::string fallback;
          const Slot& slot = slots_[static_cast<size_t>(i)];
          std::string chosen = readings[0];
          const auto choices = dict_->CandidatesFor({readings[0]}, slot.loose);
          bool picked = false;
          for (const auto& item : choices) {
            if (IsHanOnly(item.text) && Utf8Chars(item.text).size() == 1 && !dict_->IsRare(item.text)) {
              chosen = item.text;
              picked = true;
              break;
            }
          }
          if (!picked) {
            for (const auto& item : choices) {
              if (IsHanOnly(item.text) && Utf8Chars(item.text).size() == 1) {
                chosen = item.text;
                break;
              }
            }
          }
          fallback += chosen;
          texts.push_back(fallback);
        }

        // Prefer the primary char after a phrase only when this syllable cannot
        // form a dictionary word with the previous syllable (何必+問, not 文;
        // but 詞+語 → 詞語 must still win over 與).
        const std::string previous = i == 0 ? precedingChar : state.lastChar;
        const std::string contextReading = readings.empty() ? "" : StripTone(readings[0]);
        auto isDegreeChar = [](const std::string& character) {
          return character == "多" || character == "很" || character == "太" || character == "好" ||
                 character == "真" || character == "超" || character == "最" || character == "更" ||
                 character == "夠" || character == "挺" || character == "蠻" || character == "麼";
        };
        auto isVerbStartChar = [](const std::string& character) {
          static const char* kChars[] = {
              "除", "做", "工", "學", "看", "說", "聽", "讀", "寫", "走", "跑", "跳", "吃", "喝", "玩",
              "買", "賣", "用", "拿", "放", "打", "拉", "推", "開", "關", "進", "出", "上", "下", "起",
              "坐", "站", "想", "思", "考", "感", "覺", "愛", "恨", "問", "答", "回", "覆", "處", "理",
              "改", "善", "解", "決", "協", "助", "幫", "支", "持", "配", "合", "參", "與", "行", "動",
              "發", "展", "建", "設", "創", "造", "研", "究", "討", "論", "說", "明", "表", "示", "達",
              "分", "享", "提", "供", "使", "操", "作", "控", "制", "管", "經", "營", "服", "務", "照",
              "顧", "保", "護", "維", "修", "製", "生", "產", "加", "完", "成", "執", "實", "現", "到",
              "獲", "得", "取", "增", "減", "少", "變", "調", "整", "設", "定", "啟", "閉", "儲", "存",
              "刪", "確", "認", "檢", "查", "測", "試", "驗", "證", "析", "評", "估", "比", "較", "選",
              "擇", "決", "判", "斷", "繼", "續"};
          for (const char* item : kChars) {
            if (character == item) return true;
          }
          return false;
        };
        std::string nextFirst;
        if (i + 1 < n) {
          const Slot& nextSlot = slots_[static_cast<size_t>(i + 1)];
          std::string nextWord;
          if (i + 2 < n) {
            const Slot& afterNext = slots_[static_cast<size_t>(i + 2)];
            const auto phraseOptions =
                dict_->CandidatesFor({nextSlot.builder.Reading(), afterNext.builder.Reading()},
                                     nextSlot.loose || afterNext.loose);
            for (const auto& item : phraseOptions) {
              if (static_cast<int>(Utf8Chars(item.text).size()) == 2 && IsHanOnly(item.text) &&
                  !dict_->IsRare(item.text)) {
                nextWord = item.text;
                break;
              }
            }
          }
          if (nextWord.empty()) {
            const auto nextChoices = dict_->LookupChars(nextSlot.builder.Reading(), nextSlot.loose);
            if (!nextChoices.empty()) nextWord = nextChoices.front();
          }
          const auto nextChars = Utf8Chars(nextWord);
          if (!nextChars.empty()) nextFirst = nextChars.front();
        }
        const bool degreeBefore = isDegreeChar(previous);
        std::string contextPreferredChar;
        if (len == 1) {
          if (degreeBefore && contextReading == "ㄗㄠ") {
            contextPreferredChar = "糟";
          } else if (degreeBefore && contextReading == "ㄈㄢ") {
            contextPreferredChar = "煩";
          } else if (!readings.empty() && readings[0] == "ㄧˇ" && isVerbStartChar(previous) &&
                     isVerbStartChar(nextFirst)) {
            contextPreferredChar = "已";
          } else if (!readings.empty() && readings[0] == "ㄗㄞˋ" && isVerbStartChar(nextFirst) &&
                     (previous.empty() || std::string("我你他她它們正仍還").find(previous) == std::string::npos)) {
            contextPreferredChar = "再";
          }
        }
        const bool contextPreferred = !contextPreferredChar.empty();
        std::string primary;
        if (len == 1 && i > 0 && slots_[static_cast<size_t>(i - 1)].fromPhrase && !readings.empty() &&
            !startsPhrase && !contextPreferred) {
          const Slot& prev = slots_[static_cast<size_t>(i - 1)];
          bool pairExists = false;
          for (const auto& item : dict_->CandidatesFor({prev.builder.Reading(), readings[0]}, prev.loose || slots_[static_cast<size_t>(i)].loose)) {
            if (static_cast<int>(Utf8Chars(item.text).size()) == 2) {
              pairExists = true;
              break;
            }
          }
          if (!pairExists) {
            const auto choices = dict_->CandidatesFor({readings[0]}, slots_[static_cast<size_t>(i)].loose);
            for (const auto& item : choices) {
              if (IsHanOnly(item.text) && Utf8Chars(item.text).size() == 1 && !dict_->IsRare(item.text)) {
                primary = item.text;
                break;
              }
            }
            if (primary.empty()) {
              for (const auto& item : choices) {
                if (IsHanOnly(item.text) && Utf8Chars(item.text).size() == 1) {
                  primary = item.text;
                  break;
                }
              }
            }
          }
        }
        const auto unitChars =
            len == 1 ? PreferredUnitChars(readings.empty() ? "" : readings[0], loose) : std::vector<std::string>{};
        std::string habitReading;
        for (size_t r = 0; r < readings.size(); ++r) {
          if (r > 0) habitReading += ' ';
          habitReading += readings[r];
        }
        for (const auto& text : texts) {
          const auto chars = Utf8Chars(text);
          const bool fromDictionary =
              std::find(dictionaryTexts.begin(), dictionaryTexts.end(), text) != dictionaryTexts.end();
          std::string previousText;
          for (int offset = 0; offset < len; ++offset) previousText += slots_[static_cast<size_t>(i + offset)].text;
          const double keepPhrase = fromDictionary && len > 1 && text == previousText ? 1.5 : 0.0;
          const double phraseBonus =
              fromDictionary && len > 1
                  ? 12.0 * (len - 1) * (dict_->PhraseFrequency(text) > 0 ? 1.0 : 1.0 / 6.0)
                  : 0.0;
          const double unitBoost =
              len == 1 && IsNumeralChar(previous) &&
                      std::find(unitChars.begin(), unitChars.end(), text) != unitChars.end()
                  ? 4.0
                  : 0.0;
          const double habitScore =
              len == 1 && (startsPhrase || contextPreferred) ? 0.0 : dict_->HabitBonus(text, habitReading, 6.0);
          const double contextBoost = text == contextPreferredChar ? 8.0 : 0.0;
          PathState next;
          next.score = state.score + ContextScore(state.lastChar, text, i + len, readings, loose) +
                       0.18 * dict_->ScoreForConversion(text, readings.empty() ? "" : readings[0], loose) +
                       phraseBonus + keepPhrase + unitBoost + contextBoost + habitScore +
                       (!primary.empty() && text == primary ? 8.0 : 0.0);
          next.prevPos = i;
          next.prevChar = state.lastChar;
          next.text = text;
          next.lastChar = chars.empty() ? state.lastChar : chars.back();
          remember(i + len, next);
        }
      }
    }
  }

  const PathState* ending = nullptr;
  for (const auto& item : states[static_cast<size_t>(n)]) {
    if (!ending || item.second.score > ending->score) ending = &item.second;
  }

  std::vector<std::string> pieces;
  int walk = n;
  std::string cursor = ending ? ending->lastChar : "";
  while (walk > 0) {
    const auto found = states[static_cast<size_t>(walk)].find(cursor);
    if (found == states[static_cast<size_t>(walk)].end()) {
      pieces.push_back(slots_[static_cast<size_t>(walk - 1)].text);
      walk -= 1;
      const auto prevChars = Utf8Chars(slots_[static_cast<size_t>(walk)].text);
      cursor = prevChars.empty() ? "" : prevChars.back();
      continue;
    }
    pieces.push_back(found->second.text.empty() ? slots_[static_cast<size_t>(walk - 1)].text : found->second.text);
    cursor = found->second.prevChar;
    walk = found->second.prevPos >= 0 ? found->second.prevPos : walk - 1;
  }
  std::reverse(pieces.begin(), pieces.end());

  std::vector<Slot> nextSlots;
  int slotIndex = 0;
  for (const auto& piece : pieces) {
    if (slotIndex < n && hardFrozen(slotIndex)) {
      Slot slot = slots_[static_cast<size_t>(slotIndex)];
      nextSlots.push_back(slot);
      slotIndex += 1;
      continue;
    }
    const auto chars = Utf8Chars(piece);
    for (size_t i = 0; i < chars.size(); ++i) {
      if (slotIndex + static_cast<int>(i) >= n) break;
      Slot slot = slots_[static_cast<size_t>(slotIndex + static_cast<int>(i))];
      slot.text = chars[i];
      slot.fromPhrase = chars.size() > 1;
      nextSlots.push_back(slot);
    }
    slotIndex += std::max(static_cast<int>(chars.size()), 1);
  }

  if (static_cast<int>(nextSlots.size()) == n) {
    slots_ = std::move(nextSlots);
    return;
  }

  for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
    auto& slot = slots_[static_cast<size_t>(i)];
    if (hardFrozen(i)) continue;
    slot.text = FirstHanOrSelf(dict_->LookupChars(slot.builder.Reading(), slot.loose), slot.builder.Reading());
  }
}

void Composer::OpenCandidates() {
  if (!current_.Empty()) FinalizeCurrent(true);
  if (slots_.empty()) return;
  cursor_ = TargetIndex();
  if (slots_[static_cast<size_t>(cursor_)].literal) return;
  std::vector<Candidate> chars;
  std::vector<Candidate> phrases;
  std::unordered_map<std::string, bool> seen;
  auto take = [&](const std::vector<Candidate>& items, int start, bool phrase) {
    for (auto item : items) {
      if (seen[item.text]) continue;
      seen[item.text] = true;
      item.start = start;
      if (phrase && Utf8Chars(item.text).size() > 1) phrases.push_back(item);
      else chars.push_back(item);
    }
  };

  take(dict_->CandidatesFor({slots_[static_cast<size_t>(cursor_)].builder.Reading()}, slots_[static_cast<size_t>(cursor_)].loose),
       cursor_, false);

  if (dict_->Settings().phraseCandidates) {
    const int forwardLimit = std::min(6, static_cast<int>(slots_.size()) - cursor_);
    std::vector<std::string> readings;
    bool loose = false;
    for (int len = 1; len <= forwardLimit; ++len) {
      const Slot& slot = slots_[static_cast<size_t>(cursor_ + len - 1)];
      if (slot.literal) break;
      readings.push_back(slot.builder.Reading());
      loose = loose || slot.loose;
      if (len > 1) take(dict_->CandidatesFor(readings, loose), cursor_, true);
    }

    if (cursor_ == static_cast<int>(slots_.size()) - 1) {
      const int backwardLimit = std::min(6, cursor_ + 1);
      for (int len = 2; len <= backwardLimit; ++len) {
        const int start = cursor_ - len + 1;
        std::vector<std::string> spanReadings;
        bool spanLoose = false;
        bool literal = false;
        for (int i = start; i <= cursor_; ++i) {
          const Slot& slot = slots_[static_cast<size_t>(i)];
          if (slot.literal) {
            literal = true;
            break;
          }
          spanReadings.push_back(slot.builder.Reading());
          spanLoose = spanLoose || slot.loose;
        }
        if (literal) break;
        take(dict_->CandidatesFor(spanReadings, spanLoose), start, true);
      }
    }
    std::sort(phrases.begin(), phrases.end(), [](const Candidate& left, const Candidate& right) {
      if (left.score != right.score) return left.score > right.score;
      return Utf8Chars(left.text).size() > Utf8Chars(right.text).size();
    });
  }

  candidates_.clear();
  if (!chars.empty()) candidates_.push_back(chars.front());
  candidates_.insert(candidates_.end(), phrases.begin(), phrases.end());
  if (chars.size() > 1) candidates_.insert(candidates_.end(), chars.begin() + 1, chars.end());
  for (size_t index = 0; index < candidates_.size(); ++index) {
    const Candidate& item = candidates_[index];
    if (item.start < 0 || item.start >= cursor_) continue;
    const auto itemChars = Utf8Chars(item.text);
    if (item.start + static_cast<int>(itemChars.size()) - 1 != cursor_) continue;
    bool matches = true;
    for (size_t offset = 0; offset < itemChars.size(); ++offset) {
      if (slots_[static_cast<size_t>(item.start + static_cast<int>(offset))].text != itemChars[offset]) {
        matches = false;
        break;
      }
    }
    if (matches) {
      if (index > 0) {
        Candidate chosen = item;
        candidates_.erase(candidates_.begin() + static_cast<std::ptrdiff_t>(index));
        candidates_.insert(candidates_.begin(), chosen);
      }
      break;
    }
  }
  {
    const Slot& target = slots_[static_cast<size_t>(cursor_)];
    const auto unitChars = PreferredUnitChars(target.builder.Reading(), target.loose);
    if (!unitChars.empty() && IsNumeralChar(PrecedingChar(cursor_))) {
      const auto unit = std::find_if(candidates_.begin(), candidates_.end(), [&](const Candidate& item) {
        return std::find(unitChars.begin(), unitChars.end(), item.text) != unitChars.end();
      });
      if (unit != candidates_.end() && unit != candidates_.begin()) {
        Candidate chosen = *unit;
        candidates_.erase(unit);
        candidates_.insert(candidates_.begin(), chosen);
      }
    }
  }
  if (cursor_ + 1 < static_cast<int>(slots_.size()) && StartsWithNumeral(slots_[static_cast<size_t>(cursor_ + 1)].text)) {
    const auto ordinal = std::find_if(candidates_.begin(), candidates_.end(), [](const Candidate& item) { return item.text == "第"; });
    if (ordinal != candidates_.end()) {
      Candidate chosen = *ordinal;
      candidates_.erase(ordinal);
      candidates_.insert(candidates_.begin(), chosen);
    }
  }
  PlaceReadingOnFirstPage();
  candidatesOpen_ = !candidates_.empty();
  candidateIndex_ = 0;
  punctuationOpen_ = false;
  associationOpen_ = false;
  associationSeed_.clear();
}

void Composer::ApplyParticleContext() {
  auto isAdverbEnd = [](const std::string& character) {
    static const char* kChars[] = {"極", "快", "慢", "力", "聲", "靜", "細", "楚", "單", "然", "斷",
                                   "續", "烈", "情", "柔", "敢", "利", "功", "實", "慎", "禮", "貌",
                                   "嚴", "肅", "認", "心", "興", "奮", "動", "苦"};
    for (const char* item : kChars) {
      if (character == item) return true;
    }
    return false;
  };
  auto isVerbStart = [](const std::string& character) {
    static const char* kChars[] = {
        "除", "做", "工", "學", "看", "說", "聽", "讀", "寫", "走", "跑", "跳", "吃", "喝", "玩", "買",
        "賣", "用", "拿", "放", "打", "拉", "推", "開", "關", "進", "出", "上", "下", "起", "坐", "站",
        "想", "思", "考", "感", "覺", "愛", "恨", "問", "答", "回", "覆", "處", "理", "改", "善", "解",
        "決", "協", "助", "幫", "支", "持", "配", "合", "參", "與", "行", "動", "發", "展", "建", "設",
        "創", "造", "研", "究", "討", "論", "說", "明", "表", "示", "達", "分", "享", "提", "供", "使",
        "操", "作", "控", "制", "管", "經", "營", "服", "務", "照", "顧", "保", "護", "維", "修", "製",
        "生", "產", "加", "完", "成", "執", "實", "現", "達", "到", "獲", "得", "取", "增", "減", "少",
        "變", "調", "整", "設", "定", "啟", "閉", "儲", "存", "刪", "確", "認", "檢", "查", "測", "試",
        "驗", "證", "析", "評", "估", "比", "較", "選", "擇", "決", "判"};
    for (const char* item : kChars) {
      if (character == item) return true;
    }
    return false;
  };
  for (int i = 1; i + 1 < static_cast<int>(slots_.size()); ++i) {
    Slot& slot = slots_[static_cast<size_t>(i)];
    if (slot.literal || slot.locked) continue;
    if (StripTone(slot.builder.Reading()) != "ㄉㄜ") continue;
    if (slot.text != "的" && slot.text != "得") continue;
    const auto prevChars = Utf8Chars(slots_[static_cast<size_t>(i - 1)].text);
    const auto nextChars = Utf8Chars(slots_[static_cast<size_t>(i + 1)].text);
    const std::string prev = prevChars.empty() ? "" : prevChars.back();
    const std::string next = nextChars.empty() ? "" : nextChars.front();
    if (isAdverbEnd(prev) && isVerbStart(next)) {
      slot.text = "地";
      slot.fromPhrase = false;
    }
  }
}

void Composer::ApplyDateTimeUnits() {
  if (slots_.empty()) return;
  struct DateToken {
    int index = 0;
    int kind = 0;  // 0 other, 1 unit, 2 ambiguous ㄕˊ, 3 numeral, 4 literal digits
    std::string unit;
    std::string reading;
  };
  std::vector<DateToken> tokens;
  tokens.reserve(slots_.size());
  for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
    const Slot& slot = slots_[static_cast<size_t>(i)];
    DateToken token;
    token.index = i;
    if (slot.literal) {
      token.kind = IsDateDigitText(slot.text) ? 4 : 0;
    } else {
      token.reading = slot.builder.Reading();
      if (token.reading == "ㄕˊ") {
        token.kind = 2;
      } else if (const char* unit = DateUnitChar(token.reading)) {
        token.kind = 1;
        token.unit = unit;
      } else if (DateNumeralChar(token.reading)) {
        token.kind = 3;
      }
    }
    tokens.push_back(token);
  }
  auto setText = [&](const DateToken& token, const std::string& text) {
    Slot& slot = slots_[static_cast<size_t>(token.index)];
    if (slot.literal || slot.locked) return;
    slot.text = text;
    slot.fromPhrase = false;
  };

  int cursor = 0;
  const int tokenCount = static_cast<int>(tokens.size());
  while (cursor < tokenCount) {
    if (tokens[static_cast<size_t>(cursor)].kind == 0) {
      ++cursor;
      continue;
    }
    int end = cursor;
    while (end < tokenCount && tokens[static_cast<size_t>(end)].kind != 0) ++end;
    int unitCount = 0;
    int ambigCount = 0;
    bool hasRange = false;
    for (int i = cursor; i < end; ++i) {
      const DateToken& token = tokens[static_cast<size_t>(i)];
      if (token.kind == 1 && token.unit != "至") ++unitCount;
      if (token.kind == 2) ++ambigCount;
      if (token.kind == 1 && token.unit == "至" && i > cursor && i + 1 < end) hasRange = true;
    }
    const bool strong = unitCount >= 2 || hasRange || (unitCount >= 1 && ambigCount >= 2);
    if (strong) {
      for (int i = cursor; i < end; ++i) {
        const DateToken& token = tokens[static_cast<size_t>(i)];
        if (token.kind == 1) {
          setText(token, token.unit);
          continue;
        }
        if (token.kind == 3) {
          const char* mapped = DateNumeralChar(token.reading);
          if (mapped) setText(token, mapped);
          continue;
        }
        if (token.kind != 2) continue;
        const DateToken* prev = i > cursor ? &tokens[static_cast<size_t>(i - 1)] : nullptr;
        const DateToken* next = i + 1 < end ? &tokens[static_cast<size_t>(i + 1)] : nullptr;
        auto isTimeUnit = [](const std::string& unit) { return unit == "分" || unit == "秒" || unit == "點"; };
        std::string resolved = "十";
        if (prev && prev->kind == 4) {
          resolved = "時";
        } else if (prev && prev->kind == 1) {
          resolved = next && next->kind == 1 && isTimeUnit(next->unit) ? "時" : "十";
        } else if (prev && (prev->kind == 3 || prev->kind == 2)) {
          if (next && next->kind == 3) {
            int look = i + 1;
            while (look < end && (tokens[static_cast<size_t>(look)].kind == 3 ||
                                  tokens[static_cast<size_t>(look)].kind == 2)) {
              ++look;
            }
            const std::string nextUnit =
                look < end && tokens[static_cast<size_t>(look)].kind == 1 ? tokens[static_cast<size_t>(look)].unit : "";
            resolved = isTimeUnit(nextUnit) ? "時" : "十";
          }
        } else if (!prev) {
          const std::string nextUnit =
              next && next->kind == 1 ? next->unit : "";
          resolved = isTimeUnit(nextUnit) ? "時" : "十";
        }
        setText(token, resolved);
      }
    }
    cursor = end;
  }
}

void Composer::ApplyOrdinalDi() {
  for (size_t i = 0; i + 1 < slots_.size(); ++i) {
    Slot& slot = slots_[i];
    // Do not rewrite a character that already belongs to a phrase such as 目的.
    if (slot.locked || slot.literal || slot.fromPhrase) continue;
    const std::string& reading = slot.builder.Reading();
    if (reading != "ㄉㄧˋ" && !(slot.loose && StripTone(reading) == "ㄉㄧ")) continue;
    if (!StartsWithNumeral(slots_[i + 1].text)) continue;
    const auto options = dict_->LookupChars(reading, slot.loose);
    if (std::find(options.begin(), options.end(), "第") != options.end()) slot.text = "第";
  }
}

void Composer::PlaceReadingOnFirstPage() {
  if (cursor_ < 0 || cursor_ >= static_cast<int>(slots_.size())) return;
  const Slot& slot = slots_[static_cast<size_t>(cursor_)];
  if (slot.literal) return;
  const std::string reading = DisplayReading(slot.builder.Reading());
  if (reading.empty()) return;
  const auto existing = std::find_if(candidates_.begin(), candidates_.end(), [&](const Candidate& item) { return item.text == reading; });
  if (existing != candidates_.end() && existing - candidates_.begin() < kCandidatePageSize) return;
  Candidate item{reading, slot.builder.Reading(), 0, cursor_};
  if (existing != candidates_.end()) candidates_.erase(existing);
  const size_t index = std::min(candidates_.size(), static_cast<size_t>(kCandidatePageSize - 1));
  candidates_.insert(candidates_.begin() + static_cast<std::ptrdiff_t>(index), item);
}

void Composer::OpenAssociations() {
  if (!dict_->Settings().associationMenu) return;
  if (!current_.Empty()) FinalizeCurrent(true);
  if (caret_ <= 0 || slots_.empty()) return;
  const std::string seed = AssociationSeedBeforeCaret();
  if (seed.empty()) return;
  auto items = dict_->Associate(seed);
  if (items.empty()) return;
  associationSeed_ = seed;
  associationOpen_ = true;
  candidates_.clear();
  for (auto item : items) {
    item.start = caret_;
    candidates_.push_back(std::move(item));
  }
  candidateIndex_ = 0;
  candidatesOpen_ = true;
  punctuationOpen_ = false;
}

std::string Composer::AssociationSeedBeforeCaret() const {
  std::string before;
  for (int i = 0; i < caret_ && i < static_cast<int>(slots_.size()); ++i) before += slots_[static_cast<size_t>(i)].text;
  const auto chars = Utf8Chars(before);
  int start = static_cast<int>(chars.size());
  while (start > 0 && IsHanChar(chars[static_cast<size_t>(start - 1)])) start -= 1;
  if (start >= static_cast<int>(chars.size())) return {};
  const int hanCount = static_cast<int>(chars.size()) - start;
  const int limit = std::min(9, hanCount);
  for (int len = limit; len >= 2; --len) {
    std::string word;
    for (int i = static_cast<int>(chars.size()) - len; i < static_cast<int>(chars.size()); ++i) {
      word += chars[static_cast<size_t>(i)];
    }
    if (dict_->HasPhrase(word) && !dict_->Associate(word).empty()) return word;
  }
  return chars.back();
}

void Composer::LockSeedSlots(const std::string& seed) {
  int remaining = static_cast<int>(Utf8Chars(seed).size());
  for (int i = caret_ - 1; i >= 0 && remaining > 0; --i) {
    Slot& slot = slots_[static_cast<size_t>(i)];
    slot.locked = true;
    remaining -= static_cast<int>(Utf8Chars(slot.text).size());
  }
}

void Composer::ApplyAssociation(const Candidate& chosen) {
  const std::string seed = associationSeed_;
  CloseCandidates();
  if (seed.empty() || chosen.text.rfind(seed, 0) != 0) return;
  const auto seedChars = Utf8Chars(seed);
  const auto phraseChars = Utf8Chars(chosen.text);
  if (phraseChars.size() <= seedChars.size()) return;
  std::vector<std::string> readings;
  std::string current;
  for (char ch : chosen.reading) {
    if (ch == ' ' || ch == '-') {
      if (!current.empty()) readings.push_back(current);
      current.clear();
    } else {
      current.push_back(ch);
    }
  }
  if (!current.empty()) readings.push_back(current);
  LockSeedSlots(seed);
  for (size_t i = seedChars.size(); i < phraseChars.size(); ++i) {
    Slot slot;
    const std::string reading = i < readings.size() ? readings[i] : "";
    for (const auto& symbol : Utf8Chars(reading)) slot.builder.Accept(symbol);
    slot.text = phraseChars[i];
    slot.locked = true;
    slot.fromPhrase = true;
    slots_.insert(slots_.begin() + caret_, slot);
    caret_ += 1;
  }
  dict_->Learn(chosen.text);
  dict_->Remember(chosen.reading, chosen.text);
  ConvertUnlocked();
  cursor_ = TargetIndex();
}

void Composer::OpenPunctuation() {
  punctuationOpen_ = true;
  associationOpen_ = false;
  associationSeed_.clear();
  candidatesOpen_ = true;
  candidateIndex_ = 0;
  candidates_.clear();
  const auto& page = PunctuationPage();
  for (size_t i = 0; i < page.size(); ++i) {
    candidates_.push_back(Candidate{page[i], "`", static_cast<double>(page.size() - i)});
  }
}

void Composer::MoveCandidate(int delta) {
  if (candidates_.empty()) return;
  const int count = static_cast<int>(candidates_.size());
  candidateIndex_ = (candidateIndex_ + delta) % count;
  if (candidateIndex_ < 0) candidateIndex_ += count;
}

void Composer::MoveCandidateOnPage(int delta) {
  if (candidates_.empty()) return;
  const int count = static_cast<int>(candidates_.size());
  const int next = candidateIndex_ + delta;
  if (next >= 0 && next < count) {
    candidateIndex_ = next;
    return;
  }
  if (count <= kCandidatePageSize) return;
  candidateIndex_ = next < 0 ? count - 1 : 0;
}

void Composer::MoveCandidatePage(int delta) {
  if (candidates_.empty() || delta == 0) return;
  const int count = static_cast<int>(candidates_.size());
  const int pages = (count + kCandidatePageSize - 1) / kCandidatePageSize;
  if (pages <= 1) return;
  const int page = candidateIndex_ / kCandidatePageSize;
  const int offset = candidateIndex_ % kCandidatePageSize;
  int nextPage = (page + delta) % pages;
  if (nextPage < 0) nextPage += pages;
  candidateIndex_ = std::min(count - 1, nextPage * kCandidatePageSize + offset);
}

void Composer::MoveCursor(int delta) {
  MoveCursorTo(caret_ + delta);
}

void Composer::MoveCursorTo(int position) {
  if (!current_.Empty()) FinalizeCurrent(true);
  if (slots_.empty()) return;
  caret_ = std::max(0, std::min(static_cast<int>(slots_.size()), position));
  cursor_ = TargetIndex();
  CloseCandidates();
}

void Composer::RestoreAllReadings() {
  CloseCandidates();
  if (!current_.Empty()) FinalizeCurrent(true);
  for (auto& slot : slots_) {
    if (slot.literal) continue;
    const std::string reading = DisplayReading(slot.builder.Reading());
    if (reading.empty()) continue;
    slot.text = reading;
    slot.locked = true;
    slot.fromPhrase = false;
  }
  cursor_ = TargetIndex();
}

void Composer::Backspace(bool restoreReading) {
  CloseCandidates();
  if (current_.Backspace()) return;
  if (caret_ <= 0) return;
  Slot slot = slots_[static_cast<size_t>(caret_ - 1)];
  slots_.erase(slots_.begin() + (caret_ - 1));
  caret_ -= 1;
  if (restoreReading && !slot.literal && !slot.builder.Reading().empty()) current_ = slot.builder.Clone();
  cursor_ = TargetIndex();
  ConvertUnlocked();
}

void Composer::DeleteForward() {
  CloseCandidates();
  if (caret_ >= static_cast<int>(slots_.size())) return;
  slots_.erase(slots_.begin() + caret_);
  cursor_ = TargetIndex();
  ConvertUnlocked();
}

void Composer::InsertOrCommit(const std::string& text) {
  if (IsComposing()) InsertLiteral(text);
  else CommitText(text);
}

const ComposerState& Composer::InsertSymbol(const std::string& text) {
  lastCommit_.clear();
  InsertOrCommit(text);
  Refresh();
  return state_;
}

const ComposerState& Composer::InsertPaste(const std::string& text) {
  lastCommit_.clear();
  if (!IsComposing() || text.empty()) {
    Refresh();
    return state_;
  }
  CloseCandidates();
  if (!current_.Empty()) FinalizeCurrent(true);
  for (const auto& character : Utf8Chars(text)) {
    if (character == "\r") continue;
    InsertLiteral(character);
  }
  Refresh();
  return state_;
}

void Composer::InsertLiteral(const std::string& text) {
  if (!current_.Empty()) FinalizeCurrent(true);
  Slot slot;
  slot.text = ToFullWidth(text, fullWidth_);
  slot.locked = true;
  slot.literal = true;
  slots_.insert(slots_.begin() + caret_, slot);
  caret_ += 1;
  cursor_ = TargetIndex();
  ConvertUnlocked();
  CloseCandidates();
}

int Composer::TargetIndex() const {
  if (slots_.empty()) return 0;
  if (caret_ >= static_cast<int>(slots_.size())) return static_cast<int>(slots_.size()) - 1;
  return caret_;
}

void Composer::CommitComposition(bool convertPending) {
  if (!current_.Empty() && convertPending) FinalizeCurrent(true);
  std::string text;
  std::string phrase;
  std::unordered_set<std::string> notedPhrases;
  auto notePhrase = [&](const std::string& item) {
    if (!IsHanOnly(item) || Utf8Chars(item).size() < 2) return;
    dict_->NoteUse(item);
    notedPhrases.insert(item);
  };
  auto flushPhrase = [&]() {
    notePhrase(phrase);
    phrase.clear();
  };
  for (const auto& slot : slots_) {
    text += slot.text;
    if (!IsHanOnly(slot.text)) {
      flushPhrase();
      continue;
    }
    for (const auto& character : Utf8Chars(slot.text)) dict_->NoteUse(character);
    if (slot.fromPhrase) phrase += slot.text;
    else flushPhrase();
  }
  flushPhrase();
  const auto committed = Utf8Chars(text);
  if (committed.size() > 1 && committed.size() <= 6 && IsHanOnly(text) && !notedPhrases.count(text)) {
    dict_->NoteUse(text);
  }
  dict_->FlushUserFreq();
  slots_.clear();
  current_.Clear();
  cursor_ = 0;
  caret_ = 0;
  CloseCandidates();
  if (!text.empty()) CommitText(text);
}

std::string Composer::PrecedingChar(int index) const {
  for (int i = index - 1; i >= 0; --i) {
    if (i >= static_cast<int>(slots_.size())) continue;
    const auto chars = Utf8Chars(slots_[static_cast<size_t>(i)].text);
    if (!chars.empty()) return chars.back();
  }
  const auto tail = Utf8Chars(committedTail_);
  return tail.empty() ? "" : tail.back();
}

void Composer::CommitText(const std::string& text) {
  const std::string output = ToFullWidth(text, fullWidth_);
  lastCommit_ += output;
  committedTail_ += output;
  const auto chars = Utf8Chars(committedTail_);
  if (chars.size() > 8) {
    committedTail_.clear();
    for (size_t i = chars.size() - 8; i < chars.size(); ++i) committedTail_ += chars[i];
  }
}

bool Composer::IsComposing() const { return !slots_.empty() || !current_.Empty(); }

void Composer::CloseCandidates() {
  candidatesOpen_ = false;
  punctuationOpen_ = false;
  associationOpen_ = false;
  associationSeed_.clear();
  candidates_.clear();
  candidateIndex_ = 0;
}

}  // namespace HsiaoHua
