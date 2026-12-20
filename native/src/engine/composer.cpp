#include "composer.h"

#include "layout.h"
#include "utf8.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>

namespace wanyung {
namespace {

bool IsAsciiLetter(const std::string& key) {
  return key.size() == 1 && std::isalpha(static_cast<unsigned char>(key[0]));
}

bool IsDigit19(const std::string& key) { return key.size() == 1 && key[0] >= '1' && key[0] <= '9'; }

std::string FirstHanOrSelf(const std::vector<std::string>& options, const std::string& fallback) {
  for (const auto& text : options) {
    if (IsHanChar(text)) return text;
  }
  return fallback;
}

}  // namespace

Composer::Composer(Dictionary* dict) : dict_(dict) { Refresh(); }

const ComposerState& Composer::HandleKeyUp(const KeyEvent& event) {
  lastCommit_.clear();
  if (event.key == "Shift") {
    const bool tapped = shiftArmed_;
    shiftArmed_ = false;
    shiftHeld_ = false;
    if (tapped) ToggleMode();
  }
  Refresh();
  return state_;
}

const ComposerState& Composer::HandleKey(const KeyEvent& event) {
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

  if (event.meta || event.alt) {
    Refresh();
    return state_;
  }

  if (event.ctrl) {
    std::string lookup = key;
    if (lookup.size() == 1 && lookup[0] >= 'A' && lookup[0] <= 'Z') lookup[0] = static_cast<char>(lookup[0] - 'A' + 'a');
    if (const char* punct = CtrlPunctuation(lookup)) {
      InsertOrCommit(punct);
    }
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
      Backspace();
      Refresh();
      return state_;
    }
    if (key == "Enter") {
      CommitComposition(true);
      Refresh();
      return state_;
    }
    if (key == "ArrowDown" || key == "PageDown") {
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
    Backspace();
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
  if (key == "ArrowDown" || key == "PageDown") {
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
  if (key == "`") {
    OpenPunctuation();
    Refresh();
    return state_;
  }
  if (candidatesOpen_ && IsDigit19(key)) {
    ChooseCandidate(key[0] - '1');
    Refresh();
    return state_;
  }

  if (!event.literal) {
    if (const char* mapped = MapDaqian(key)) {
      if (IsBopomofo(mapped)) {
        InputSymbol(mapped);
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
  if (event.meta || event.alt) return false;
  if (key == "Shift") return false;
  if (event.ctrl) return CtrlPunctuation(key) != nullptr;
  if (mode_ == "en") {
    if (!IsComposing()) return false;
    if (punctuationOpen_ || candidatesOpen_) return true;
    return key == "Escape" || key == "Backspace" || key == "Enter" || key == " " || key == "ArrowDown" ||
           key == "ArrowUp" || key == "ArrowLeft" || key == "ArrowRight" || key == "PageDown" || key == "PageUp" ||
           key.size() == 1;
  }
  if (event.shift && IsAsciiLetter(key)) return true;
  if (punctuationOpen_ || candidatesOpen_) return true;
  if (key == "`") return true;
  if (MapDaqian(key) && IsBopomofo(MapDaqian(key))) return true;
  if (!IsComposing()) return false;
  return key == "Escape" || key == "Backspace" || key == "Enter" || key == " " || key == "ArrowDown" ||
         key == "ArrowUp" || key == "ArrowLeft" || key == "ArrowRight" || key == "PageDown" || key == "PageUp" ||
         key.size() == 1;
}

void Composer::ChooseCandidate(int index) {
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

  const int start = TargetIndex();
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

  if (static_cast<int>(chars.size()) != end - start) {
    slots_.erase(slots_.begin() + start, slots_.begin() + end);
    candidatesOpen_ = false;
    candidates_.clear();
    ConvertUnlocked();
    CommitText(chosen.text);
    if (!slots_.empty()) CommitComposition(true);
    dict_->Learn(chosen.text);
    Refresh();
    return;
  }

  for (int i = start; i < end; ++i) {
    slots_[static_cast<size_t>(i)].text = chars[static_cast<size_t>(i - start)];
    slots_[static_cast<size_t>(i)].locked = true;
  }
  dict_->Learn(chosen.text);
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
}

bool Composer::HandleCandidateKeys(const std::string& key) {
  if (key == "Escape") {
    CloseCandidates();
    return true;
  }
  if (key == "ArrowDown" || key == "ArrowRight" || key == " ") {
    MoveCandidate(1);
    return true;
  }
  if (key == "ArrowUp" || key == "ArrowLeft") {
    MoveCandidate(-1);
    return true;
  }
  if (key == "Enter") {
    ChooseCandidate(candidateIndex_);
    return true;
  }
  if (IsDigit19(key)) {
    ChooseCandidate(key[0] - '1');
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
    if (current_.Complete()) FinalizeCurrent(false);
    else CloseCandidates();
    return;
  }
  if (!current_.Empty()) FinalizeCurrent(true);
  if (current_.CanAccept(symbol)) {
    current_.Accept(symbol);
    if (current_.Complete()) FinalizeCurrent(false);
  }
}

void Composer::HandleSpace() {
  if (!current_.Empty()) {
    if (current_.tone.empty()) current_.tone = "ˉ";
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
}

void Composer::ConvertRange() {
  const int n = static_cast<int>(slots_.size());
  if (n == 0) return;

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
      if (currentSlot.locked) {
        const auto chars = Utf8Chars(currentSlot.text);
        PathState next;
        next.score = state.score + 50 + dict_->SequenceScore(state.lastChar, currentSlot.text);
        next.prevPos = i;
        next.prevChar = state.lastChar;
        next.text = currentSlot.text;
        next.lastChar = chars.empty() ? state.lastChar : chars.back();
        remember(i + 1, next);
        continue;
      }

      for (int len = 1; len <= std::min(6, n - i); ++len) {
        bool locked = false;
        bool loose = false;
        std::vector<std::string> readings;
        for (int offset = 0; offset < len; ++offset) {
          const Slot& slot = slots_[static_cast<size_t>(i + offset)];
          if (slot.locked) locked = true;
          loose = loose || slot.loose;
          readings.push_back(slot.builder.Reading());
        }
        if (locked) break;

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
          next.score = state.score + dict_->SequenceScore(state.lastChar, text) +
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
    const auto chars = Utf8Chars(piece);
    for (size_t i = 0; i < chars.size(); ++i) {
      if (slotIndex + static_cast<int>(i) >= n) break;
      Slot slot = slots_[static_cast<size_t>(slotIndex + static_cast<int>(i))];
      slot.text = chars[i];
      nextSlots.push_back(slot);
    }
    slotIndex += std::max(static_cast<int>(chars.size()), 1);
  }

  if (static_cast<int>(nextSlots.size()) == n) {
    slots_ = std::move(nextSlots);
    return;
  }

  for (auto& slot : slots_) {
    if (slot.locked) continue;
    slot.text = FirstHanOrSelf(dict_->LookupChars(slot.builder.Reading(), slot.loose), slot.builder.Reading());
  }
}

void Composer::OpenCandidates() {
  if (!current_.Empty()) FinalizeCurrent(true);
  if (slots_.empty()) return;
  cursor_ = TargetIndex();
  if (slots_[static_cast<size_t>(cursor_)].literal) return;
  std::vector<Candidate> collected;
  std::vector<std::string> readings;
  bool loose = false;
  for (int len = 1; len <= std::min(6, static_cast<int>(slots_.size()) - cursor_); ++len) {
    const Slot& slot = slots_[static_cast<size_t>(cursor_ + len - 1)];
    if (slot.literal) break;
    readings.push_back(slot.builder.Reading());
    loose = loose || slot.loose;
    const auto items = dict_->CandidatesFor(readings, loose);
    collected.insert(collected.end(), items.begin(), items.end());
  }
  std::unordered_map<std::string, bool> seen;
  candidates_.clear();
  for (const auto& item : collected) {
    if (seen[item.text]) continue;
    seen[item.text] = true;
    candidates_.push_back(item);
  }
  candidatesOpen_ = !candidates_.empty();
  candidateIndex_ = 0;
  punctuationOpen_ = false;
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

void Composer::MoveCursor(int delta) {
  if (!current_.Empty()) FinalizeCurrent(true);
  if (slots_.empty()) return;
  caret_ = std::max(0, std::min(static_cast<int>(slots_.size()), caret_ + delta));
  cursor_ = TargetIndex();
  CloseCandidates();
}

void Composer::Backspace() {
  CloseCandidates();
  if (current_.Backspace()) return;
  if (caret_ <= 0) return;
  slots_.erase(slots_.begin() + (caret_ - 1));
  caret_ -= 1;
  cursor_ = TargetIndex();
  ConvertUnlocked();
}

void Composer::InsertOrCommit(const std::string& text) {
  if (IsComposing()) InsertLiteral(text);
  else CommitText(text);
}

void Composer::InsertLiteral(const std::string& text) {
  if (!current_.Empty()) FinalizeCurrent(true);
  Slot slot;
  slot.text = text;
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
  for (const auto& slot : slots_) text += slot.text;
  slots_.clear();
  current_.Clear();
  cursor_ = 0;
  caret_ = 0;
  CloseCandidates();
  if (!text.empty()) CommitText(text);
}

void Composer::CommitText(const std::string& text) { lastCommit_ += text; }

bool Composer::IsComposing() const { return !slots_.empty() || !current_.Empty(); }

void Composer::CloseCandidates() {
  candidatesOpen_ = false;
  punctuationOpen_ = false;
  candidates_.clear();
  candidateIndex_ = 0;
}

}  // namespace wanyung
