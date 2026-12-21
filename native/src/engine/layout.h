#pragma once

#include "bopomofo.h"

#include <string>
#include <vector>

namespace HsiaoHua {

const char* MapLayout(const std::string& layout, const std::string& key, const SyllableBuilder& syllable);
void RewriteHsu(SyllableBuilder& syllable);
const char* CtrlPunctuation(const std::string& key);
const std::vector<std::string>& PunctuationPage();

}  // namespace HsiaoHua
