#include "bopomofo.h"

#include "utf8.h"

namespace HsiaoHua {
namespace {

bool InSet(const std::string& symbol, const char* const* items, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (symbol == items[i]) return true;
  }
  return false;
}

const char* kInitials[] = {"ㄅ", "ㄆ", "ㄇ", "ㄈ", "ㄉ", "ㄊ", "ㄋ", "ㄌ", "ㄍ", "ㄎ", "ㄏ",
                           "ㄐ", "ㄑ", "ㄒ", "ㄓ", "ㄔ", "ㄕ", "ㄖ", "ㄗ", "ㄘ", "ㄙ"};
const char* kMedials[] = {"ㄧ", "ㄨ", "ㄩ"};
const char* kFinals[] = {"ㄚ", "ㄛ", "ㄜ", "ㄝ", "ㄞ", "ㄟ", "ㄠ", "ㄡ", "ㄢ", "ㄣ", "ㄤ", "ㄥ", "ㄦ"};
const char* kTones[] = {"ˊ", "ˇ", "ˋ", "˙", "ˉ"};

bool IsInitial(const std::string& symbol) { return InSet(symbol, kInitials, sizeof(kInitials) / sizeof(kInitials[0])); }
bool IsMedial(const std::string& symbol) { return InSet(symbol, kMedials, sizeof(kMedials) / sizeof(kMedials[0])); }
bool IsFinal(const std::string& symbol) { return InSet(symbol, kFinals, sizeof(kFinals) / sizeof(kFinals[0])); }
bool IsTone(const std::string& symbol) { return InSet(symbol, kTones, sizeof(kTones) / sizeof(kTones[0])); }

}  // namespace

bool IsBopomofo(const std::string& symbol) {
  return IsInitial(symbol) || IsMedial(symbol) || IsFinal(symbol) || IsTone(symbol);
}

bool SyllableBuilder::Empty() const { return initial.empty() && medial.empty() && final.empty() && tone.empty(); }

std::string SyllableBuilder::Reading() const {
  const std::string body = initial + medial + final;
  if (body.empty()) return {};
  if (tone.empty() || tone == "ˉ") return body;
  return body + tone;
}

bool SyllableBuilder::Complete() const { return !Reading().empty() && !tone.empty(); }

SyllableBuilder SyllableBuilder::Clone() const { return *this; }

bool SyllableBuilder::CanAccept(const std::string& symbol) const {
  if (IsTone(symbol)) return !initial.empty() || !medial.empty() || !final.empty();
  if (IsInitial(symbol)) return initial.empty() && tone.empty();
  if (IsMedial(symbol)) return medial.empty() && tone.empty();
  if (IsFinal(symbol)) return final.empty() && tone.empty();
  return false;
}

bool SyllableBuilder::Accept(const std::string& symbol) {
  if (!CanAccept(symbol)) return false;
  if (IsInitial(symbol)) initial = symbol;
  else if (IsMedial(symbol)) medial = symbol;
  else if (IsFinal(symbol)) final = symbol;
  else if (IsTone(symbol)) tone = symbol;
  return true;
}

bool SyllableBuilder::Backspace() {
  if (!tone.empty()) {
    tone.clear();
    return true;
  }
  if (!final.empty()) {
    final.clear();
    return true;
  }
  if (!medial.empty()) {
    medial.clear();
    return true;
  }
  if (!initial.empty()) {
    initial.clear();
    return true;
  }
  return false;
}

void SyllableBuilder::Clear() {
  initial.clear();
  medial.clear();
  final.clear();
  tone.clear();
}

}  // namespace HsiaoHua
