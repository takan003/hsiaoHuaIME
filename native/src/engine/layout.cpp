#include "layout.h"

#include <unordered_map>

namespace HsiaoHua {
namespace {

std::string LowerAscii(const std::string& key) {
  if (key.size() != 1) return key;
  char ch = key[0];
  if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  return std::string(1, ch);
}

const std::unordered_map<std::string, const char*> kDaqian = {
    {"1", "ㄅ"}, {"2", "ㄉ"}, {"3", "ˇ"}, {"4", "ˋ"}, {"5", "ㄓ"}, {"6", "ˊ"}, {"7", "˙"},
    {"8", "ㄚ"}, {"9", "ㄞ"}, {"0", "ㄢ"}, {"-", "ㄦ"}, {"q", "ㄆ"}, {"w", "ㄊ"}, {"e", "ㄍ"},
    {"r", "ㄐ"}, {"t", "ㄔ"}, {"y", "ㄗ"}, {"u", "ㄧ"}, {"i", "ㄛ"}, {"o", "ㄟ"}, {"p", "ㄣ"},
    {"a", "ㄇ"}, {"s", "ㄋ"}, {"d", "ㄎ"}, {"f", "ㄑ"}, {"g", "ㄕ"}, {"h", "ㄘ"}, {"j", "ㄨ"},
    {"k", "ㄜ"}, {"l", "ㄠ"}, {";", "ㄤ"}, {"z", "ㄈ"}, {"x", "ㄌ"}, {"c", "ㄏ"}, {"v", "ㄒ"},
    {"b", "ㄖ"}, {"n", "ㄙ"}, {"m", "ㄩ"}, {",", "ㄝ"}, {".", "ㄡ"}, {"/", "ㄥ"},
};

const std::unordered_map<std::string, const char*> kEten = {
    {"b", "ㄅ"}, {"p", "ㄆ"}, {"m", "ㄇ"}, {"f", "ㄈ"}, {"d", "ㄉ"}, {"t", "ㄊ"}, {"n", "ㄋ"}, {"l", "ㄌ"},
    {"v", "ㄍ"}, {"k", "ㄎ"}, {"h", "ㄏ"}, {"g", "ㄐ"}, {"7", "ㄑ"}, {"c", "ㄒ"}, {",", "ㄓ"}, {".", "ㄔ"},
    {"/", "ㄕ"}, {"j", "ㄖ"}, {";", "ㄗ"}, {"'", "ㄘ"}, {"s", "ㄙ"}, {"e", "ㄧ"}, {"x", "ㄨ"}, {"u", "ㄩ"},
    {"a", "ㄚ"}, {"o", "ㄛ"}, {"r", "ㄜ"}, {"w", "ㄝ"}, {"i", "ㄞ"}, {"q", "ㄟ"}, {"z", "ㄠ"}, {"y", "ㄡ"},
    {"8", "ㄢ"}, {"9", "ㄣ"}, {"0", "ㄤ"}, {"-", "ㄥ"}, {"=", "ㄦ"},
    {"2", "ˊ"}, {"3", "ˇ"}, {"4", "ˋ"}, {"1", "˙"},
};

const std::unordered_map<std::string, const char*> kJingye = {
    {"2", "ㄅ"}, {"w", "ㄆ"}, {"s", "ㄇ"}, {"x", "ㄈ"}, {"3", "ㄉ"}, {"e", "ㄊ"}, {"d", "ㄋ"}, {"c", "ㄌ"},
    {"r", "ㄍ"}, {"f", "ㄎ"}, {"v", "ㄏ"}, {"t", "ㄐ"}, {"g", "ㄑ"}, {"b", "ㄒ"}, {"6", "ㄓ"}, {"y", "ㄔ"},
    {"h", "ㄕ"}, {"n", "ㄖ"}, {"u", "ㄗ"}, {"j", "ㄘ"}, {"m", "ㄙ"}, {"-", "ㄧ"}, {"[", "ㄨ"}, {"'", "ㄩ"},
    {"8", "ㄚ"}, {"i", "ㄛ"}, {"k", "ㄜ"}, {",", "ㄝ"}, {"9", "ㄞ"}, {"o", "ㄟ"}, {"l", "ㄠ"}, {".", "ㄡ"},
    {"0", "ㄢ"}, {"p", "ㄣ"}, {";", "ㄤ"}, {"/", "ㄥ"}, {"=", "ㄦ"},
    {"q", "ˊ"}, {"a", "ˇ"}, {"z", "ˋ"}, {"1", "˙"},
};

const std::unordered_map<std::string, const char*> kHsuStart = {
    {"b", "ㄅ"}, {"p", "ㄆ"}, {"m", "ㄇ"}, {"f", "ㄈ"}, {"d", "ㄉ"}, {"t", "ㄊ"}, {"n", "ㄋ"}, {"l", "ㄌ"},
    {"g", "ㄍ"}, {"k", "ㄎ"}, {"h", "ㄏ"}, {"j", "ㄓ"}, {"v", "ㄔ"}, {"c", "ㄕ"}, {"r", "ㄖ"}, {"z", "ㄗ"},
    {"a", "ㄘ"}, {"s", "ㄙ"}, {"e", "ㄧ"}, {"x", "ㄨ"}, {"u", "ㄩ"}, {"y", "ㄚ"}, {"i", "ㄞ"}, {"w", "ㄠ"},
    {"o", "ㄡ"},
};

const std::unordered_map<std::string, const char*> kHsuLater = {
    {"e", "ㄧ"}, {"x", "ㄨ"}, {"u", "ㄩ"}, {"y", "ㄚ"}, {"h", "ㄛ"}, {"g", "ㄜ"}, {"i", "ㄞ"}, {"a", "ㄟ"},
    {"w", "ㄠ"}, {"o", "ㄡ"}, {"m", "ㄢ"}, {"n", "ㄣ"}, {"k", "ㄤ"}, {"l", "ㄥ"},
};

const std::unordered_map<std::string, const char*> kHsuTone = {
    {"d", "ˊ"}, {"f", "ˇ"}, {"j", "ˋ"}, {"s", "˙"},
};

const std::unordered_map<std::string, const char*> kCtrl = {
    {",", "，"}, {".", "。"}, {"'", "、"}, {";", "；"}, {"/", "？"},
    {"l", "："}, {"1", "！"}, {"[", "「"}, {"]", "」"},
};

const char* Lookup(const std::unordered_map<std::string, const char*>& table, const std::string& key) {
  const auto found = table.find(key);
  return found == table.end() ? nullptr : found->second;
}

}  // namespace

const char* MapLayout(const std::string& layout, const std::string& key, const SyllableBuilder& syllable) {
  if (key.size() != 1) return nullptr;
  const std::string normalized = LowerAscii(key);
  if (layout == "eten") return Lookup(kEten, normalized);
  if (layout == "jingye") return Lookup(kJingye, normalized);
  if (layout == "hsu") {
    const bool started = !syllable.initial.empty() || !syllable.medial.empty() || !syllable.final.empty();
    if (started && syllable.tone.empty()) {
      if (const char* tone = Lookup(kHsuTone, normalized)) return tone;
    }
    if (!started) return Lookup(kHsuStart, normalized);
    if (normalized == "e" && !syllable.medial.empty()) return "ㄝ";
    if (!syllable.medial.empty() || !syllable.final.empty()) return nullptr;
    return Lookup(kHsuLater, normalized);
  }
  return Lookup(kDaqian, normalized);
}

void RewriteHsu(SyllableBuilder& syllable) {
  if ((syllable.initial == "ㄓ" || syllable.initial == "ㄍ") && (syllable.medial == "ㄧ" || syllable.medial == "ㄩ")) {
    syllable.initial = "ㄐ";
  } else if (syllable.initial == "ㄔ" && (syllable.medial == "ㄧ" || syllable.medial == "ㄩ")) {
    syllable.initial = "ㄑ";
  } else if (syllable.initial == "ㄕ" && (syllable.medial == "ㄧ" || syllable.medial == "ㄩ")) {
    syllable.initial = "ㄒ";
  }
  if (syllable.tone.empty() || !syllable.medial.empty() || !syllable.final.empty()) return;
  std::string next;
  if (syllable.initial == "ㄍ") next = "ㄜ";
  else if (syllable.initial == "ㄏ") next = "ㄛ";
  else if (syllable.initial == "ㄇ") next = "ㄢ";
  else if (syllable.initial == "ㄋ") next = "ㄣ";
  else if (syllable.initial == "ㄎ") next = "ㄤ";
  else if (syllable.initial == "ㄌ") next = "ㄦ";
  if (next.empty()) return;
  syllable.initial.clear();
  syllable.final = next;
}

const char* CtrlPunctuation(const std::string& key) {
  return Lookup(kCtrl, LowerAscii(key));
}

const std::vector<std::string>& PunctuationPage() {
  static const std::vector<std::string> page = {"，", "。", "、", "；", "：", "？", "！", "「",
                                                "」", "『", "』", "（", "）", "…", "—", "·"};
  return page;
}

}  // namespace HsiaoHua
