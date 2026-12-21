#pragma once

#include <string>
#include <vector>

namespace HsiaoHua {

std::vector<std::string> Utf8Chars(const std::string& text);
bool IsHanChar(const std::string& character);
bool IsHanOnly(const std::string& text);
std::string StripTone(const std::string& reading);
bool HasTone(const std::string& reading);
std::string DisplayReading(const std::string& reading);
std::wstring Utf8ToWide(const std::string& text);
std::string WideToUtf8(const std::wstring& text);
int Utf16Length(const std::string& text);
int Utf16Offset(const std::string& text, int codePointOffset);

}  // namespace HsiaoHua
