#include "layout.h"

#include <unordered_map>

namespace wanyung {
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

const std::unordered_map<std::string, const char*> kCtrl = {
    {",", "，"}, {".", "。"}, {"'", "、"}, {";", "；"}, {"/", "？"},
    {"l", "："}, {"1", "！"}, {"[", "「"}, {"]", "」"},
};

}  // namespace

const char* MapDaqian(const std::string& key) {
  if (key.size() != 1) return nullptr;
  const auto found = kDaqian.find(LowerAscii(key));
  return found == kDaqian.end() ? nullptr : found->second;
}

const char* CtrlPunctuation(const std::string& key) {
  const auto found = kCtrl.find(LowerAscii(key));
  return found == kCtrl.end() ? nullptr : found->second;
}

const std::vector<std::string>& PunctuationPage() {
  static const std::vector<std::string> page = {"，", "。", "、", "；", "：", "？", "！", "「",
                                                "」", "『", "』", "（", "）", "…", "—", "·"};
  return page;
}

}  // namespace wanyung
