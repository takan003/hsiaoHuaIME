#pragma once

#include <string>
#include <vector>

namespace wanyung {

const char* MapDaqian(const std::string& key);
const char* CtrlPunctuation(const std::string& key);
const std::vector<std::string>& PunctuationPage();

}  // namespace wanyung
