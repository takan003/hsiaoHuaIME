#include "composer.h"

#include "layout.h"
#include "utf8.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <unordered_set>

namespace wanyung {
namespace {

bool IsAsciiLetter(const std::string& key) {
  return key.size() == 1 && std::isalpha(static_cast<unsigned char>(key[0]));
}

bool IsDigit19(const std::string& key) { return key.size() == 1 && key[0] >= '1' && key[0] <= '9'; }

bool StartsWithNumeral(const std::string& text) {
  const auto chars = Utf8Chars(text);
  if (chars.empty()) return false;
  const std::string& first = chars.front();
  if (first.size() == 1 && first[0] >= '0' && first[0] <= '9') return true;
  static const char* kNumerals[] = {"０", "１", "２", "３", "４", "５", "６", "７", "８", "９", "零", "〇", "一", "二",
                                    "三", "四", "五", "六", "七", "八", "九", "十", "百", "千", "萬", "億", "兩", "壹",
                                    "貳", "參", "肆", "伍", "陸", "柒", "捌", "玖", "拾", "佰", "仟"};
  for (const char* numeral : kNumerals) {
    if (first == numeral) return true;
  }
  return false;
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

std::string ChordOf(const KeyEvent& event) {
  std::string chord;
  if (event.ctrl) chord += "Ctrl+";
  if (event.shift) chord += "Shift+";
  if (event.alt) chord += "Alt+";
  std::string key = event.key == " " ? "Space" : event.key;
  if (key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z') key[0] = static_cast<char>(key[0] - 'A' + 'a');
  chord += key;
  return chord;
}

std::string NormalizeChord(std::string chord) {
  const auto plus = chord.find_last_of('+');
  if (plus == std::string::npos) {
    if (chord.size() == 1 && chord[0] >= 'A' && chord[0] <= 'Z') chord[0] = static_cast<char>(chord[0] - 'A' + 'a');
    return chord;
  }
  if (plus + 2 == chord.size() && chord[plus + 1] >= 'A' && chord[plus + 1] <= 'Z') {
    chord[plus + 1] = static_cast<char>(chord[plus + 1] - 'A' + 'a');
  }
  return chord;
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
    const bool tapped = ctrlArmed_;
    ctrlArmed_ = false;
    ctrlHeld_ = false;
    if (tapped) AcceptSuggestion();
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
    if (!IsComposing()) return false;
    if (punctuationOpen_ || candidatesOpen_) return true;
    return key == "Escape" || key == "Backspace" || key == "Enter" || key == " " || key == "ArrowDown" ||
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
  return key == "Escape" || key == "Backspace" || key == "Enter" || key == " " || key == "ArrowDown" ||
         key == "ArrowUp" || key == "ArrowLeft" || key == "ArrowRight" || key == "PageDown" || key == "PageUp" ||
         key.size() == 1;
}

void Composer::ChooseCandidate(int index) {
  dict_->ReloadUserData();
  if (index < 0 || index >= static_cast<int>(candidates_.size())) return;
  const Candidate chosen = candidates_[static_cast<size_t>(index)];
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
  suggestionText_.clear();
  suggestionReading_.clear();
  suggestionRemainder_.clear();
  suggestionStart_ = 0;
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
  RefreshSuggestion();
  state_.suggestion = suggestionRemainder_;
  state_.suggestionText = suggestionText_;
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
  candidatesOpen_ = false;
  candidates_.clear();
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
  size_t index = 0;
  while (index < original.size()) {
    if (original[index].literal) {
      rebuilt.push_back(original[index]);
      index += 1;
      continue;
    }
    size_t end = index;
    while (end < original.size() && !original[end].literal) end += 1;
    slots_.assign(original.begin() + static_cast<long>(index), original.begin() + static_cast<long>(end));
    ConvertRange();
    rebuilt.insert(rebuilt.end(), slots_.begin(), slots_.end());
    index = end;
  }
  slots_ = std::move(rebuilt);
  ApplyOrdinalDi();
}

double Composer::ContextScore(const std::string& prev, const std::string& text, int end) const {
  const std::string& mode = dict_->Settings().association;
  if (mode == "off") return 0;
  const double forward = dict_->SequenceScore(prev, text);
  const auto chars = Utf8Chars(text);
  std::string next;
  for (int i = end; i < static_cast<int>(slots_.size()) && next.empty(); ++i) {
    const auto following = Utf8Chars(slots_[static_cast<size_t>(i)].text);
    if (!following.empty()) next = following.front();
  }
  double backward = 0;
  for (size_t i = 0; i < chars.size(); ++i) {
    const std::string after = i + 1 < chars.size() ? chars[i + 1] : next;
    if (!after.empty()) backward += dict_->CharLogProb(chars[i], after);
  }
  if (mode == "forward") return forward;
  if (mode == "backward") return backward;
  if (mode == "forward-then-backward") return forward + 0.35 * backward;
  return backward + 0.35 * forward;
}

void Composer::ApplyCharacterHabit() {
  if (!dict_->Settings().candidateHabit) return;
  for (auto& slot : slots_) {
    if (slot.locked || slot.literal) continue;
    if (slot.fromPhrase && dict_->Settings().association != "off") continue;
    const std::string preferred = dict_->PreferredChar(slot.builder.Reading());
    if (preferred.empty()) continue;
    const auto options = dict_->LookupChars(slot.builder.Reading(), slot.loose);
    if (std::find(options.begin(), options.end(), preferred) != options.end()) slot.text = preferred;
  }
}

void Composer::ConvertRange() {
  const int n = static_cast<int>(slots_.size());
  if (n == 0) return;
  int freezeEnd = -1;
  for (int i = 0; i < n; ++i) {
    if (slots_[static_cast<size_t>(i)].locked) freezeEnd = i;
  }
  auto frozen = [&](int index) {
    return index <= freezeEnd || slots_[static_cast<size_t>(index)].locked;
  };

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

    for (const auto& state : incoming) {
      if (frozen(i)) {
        const auto chars = Utf8Chars(currentSlot.text);
        PathState next;
        next.score = state.score + 50 + ContextScore(state.lastChar, currentSlot.text, i + 1);
        next.prevPos = i;
        next.prevChar = state.lastChar;
        next.text = currentSlot.text;
        next.lastChar = chars.empty() ? state.lastChar : chars.back();
        remember(i + 1, next);
        continue;
      }

      for (int len = 1; len <= std::min(6, n - i); ++len) {
        bool blocked = false;
        bool loose = false;
        std::vector<std::string> readings;
        for (int offset = 0; offset < len; ++offset) {
          const Slot& slot = slots_[static_cast<size_t>(i + offset)];
          if (frozen(i + offset)) blocked = true;
          loose = loose || slot.loose;
          readings.push_back(slot.builder.Reading());
        }
        if (blocked) break;

        std::vector<std::string> texts;
        for (const auto& item : dict_->CandidatesFor(readings, loose)) {
          if (static_cast<int>(Utf8Chars(item.text).size()) == len && IsHanOnly(item.text)) texts.push_back(item.text);
          if (texts.size() >= 12) break;
        }
        if (texts.empty()) {
          std::string fallback;
          for (int offset = 0; offset < len; ++offset) {
            const Slot& slot = slots_[static_cast<size_t>(i + offset)];
            fallback += FirstHanOrSelf(dict_->LookupChars(readings[static_cast<size_t>(offset)], slot.loose),
                                       readings[static_cast<size_t>(offset)]);
          }
          texts.push_back(fallback);
        }

        for (const auto& text : texts) {
          const auto chars = Utf8Chars(text);
          PathState next;
          next.score = state.score + ContextScore(state.lastChar, text, i + len) +
                       0.18 * dict_->Score(text, readings.empty() ? "" : readings[0]);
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
    if (slotIndex < n && frozen(slotIndex)) {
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
    ApplyCharacterHabit();
    return;
  }

  for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
    auto& slot = slots_[static_cast<size_t>(i)];
    if (frozen(i)) continue;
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
}

void Composer::ApplyOrdinalDi() {
  for (size_t i = 0; i + 1 < slots_.size(); ++i) {
    Slot& slot = slots_[i];
    if (slot.locked || slot.literal) continue;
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

void Composer::OpenPunctuation() {
  punctuationOpen_ = true;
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
  const int pageStart = (candidateIndex_ / kCandidatePageSize) * kCandidatePageSize;
  const int pageCount = std::min(kCandidatePageSize, count - pageStart);
  const int offset = candidateIndex_ - pageStart;
  int next = (offset + delta) % pageCount;
  if (next < 0) next += pageCount;
  candidateIndex_ = pageStart + next;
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

void Composer::CommitText(const std::string& text) { lastCommit_ += ToFullWidth(text, fullWidth_); }

bool Composer::IsComposing() const { return !slots_.empty() || !current_.Empty(); }

void Composer::CloseCandidates() {
  candidatesOpen_ = false;
  punctuationOpen_ = false;
  candidates_.clear();
  candidateIndex_ = 0;
}

void Composer::RefreshSuggestion() {
  suggestionText_.clear();
  suggestionReading_.clear();
  suggestionRemainder_.clear();
  suggestionStart_ = 0;
  if (!dict_->Settings().suggestionEnabled) return;
  if (mode_ != "zh" || candidatesOpen_ || punctuationOpen_) return;
  if (!current_.Empty() || slots_.empty() || caret_ != static_cast<int>(slots_.size())) return;

  // Suggestions follow the words just typed. A comma or an earlier phrase must
  // not hide the completion for the tail, such as 帥 -> 哥.
  size_t start = slots_.size();
  while (start > 0) {
    const Slot& slot = slots_[start - 1];
    if (slot.literal || !IsHanOnly(slot.text) || Utf8Chars(slot.text).size() != 1) break;
    --start;
  }
  for (size_t index = start; index < slots_.size(); ++index) {
    std::string prefix;
    std::vector<std::string> readings;
    std::vector<bool> loose;
    for (size_t i = index; i < slots_.size(); ++i) {
      prefix += slots_[i].text;
      readings.push_back(slots_[i].builder.Reading());
      loose.push_back(slots_[i].loose);
    }
    const Completion hit = dict_->SuggestCompletion(prefix, readings, loose);
    if (hit.remainder.empty()) continue;
    suggestionStart_ = static_cast<int>(index);
    suggestionText_ = hit.text;
    suggestionReading_ = hit.reading;
    suggestionRemainder_ = hit.remainder;
    return;
  }
}

void Composer::AcceptSuggestion() {
  RefreshSuggestion();
  if (suggestionText_.empty() || suggestionRemainder_.empty()) return;
  const auto chars = Utf8Chars(suggestionText_);
  std::vector<std::string> readings;
  std::string current;
  for (char ch : suggestionReading_) {
    if (ch == ' ') {
      if (!current.empty()) readings.push_back(current);
      current.clear();
    } else {
      current.push_back(ch);
    }
  }
  if (!current.empty()) readings.push_back(current);
  const size_t matched = slots_.size() - static_cast<size_t>(suggestionStart_);
  if (chars.size() != readings.size() || matched == 0 || suggestionStart_ < 0 || chars.size() <= matched) return;
  if (!current_.Empty()) FinalizeCurrent(true);
  for (size_t i = 0; i < matched; ++i) {
    Slot& slot = slots_[static_cast<size_t>(suggestionStart_) + i];
    slot.text = chars[i];
    slot.locked = true;
    slot.fromPhrase = true;
  }
  for (size_t i = matched; i < chars.size(); ++i) {
    Slot slot;
    slot.builder = BuilderFromReading(readings[i]);
    slot.text = chars[i];
    slot.locked = true;
    slot.fromPhrase = true;
    slots_.push_back(slot);
  }
  caret_ = static_cast<int>(slots_.size());
  cursor_ = TargetIndex();
  dict_->Learn(suggestionText_);
  dict_->Remember(suggestionReading_, suggestionText_);
  CloseCandidates();
}

}  // namespace wanyung
