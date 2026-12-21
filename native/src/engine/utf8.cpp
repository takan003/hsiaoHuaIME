#include "utf8.h"

#include <windows.h>

namespace HsiaoHua {
namespace {

bool DecodeOne(const std::string& text, size_t& index, unsigned& codepoint, std::string& raw) {
  if (index >= text.size()) return false;
  const unsigned char lead = static_cast<unsigned char>(text[index]);
  size_t length = 1;
  if ((lead & 0x80) == 0) {
    length = 1;
    codepoint = lead;
  } else if ((lead & 0xE0) == 0xC0) {
    length = 2;
    codepoint = lead & 0x1F;
  } else if ((lead & 0xF0) == 0xE0) {
    length = 3;
    codepoint = lead & 0x0F;
  } else if ((lead & 0xF8) == 0xF0) {
    length = 4;
    codepoint = lead & 0x07;
  } else {
    raw = text.substr(index, 1);
    codepoint = lead;
    index += 1;
    return true;
  }
  if (index + length > text.size()) {
    raw = text.substr(index);
    index = text.size();
    return true;
  }
  for (size_t i = 1; i < length; ++i) {
    const unsigned char next = static_cast<unsigned char>(text[index + i]);
    if ((next & 0xC0) != 0x80) {
      raw = text.substr(index, 1);
      codepoint = lead;
      index += 1;
      return true;
    }
    codepoint = (codepoint << 6) | (next & 0x3F);
  }
  raw = text.substr(index, length);
  index += length;
  return true;
}

bool IsToneMark(const std::string& character) {
  return character == "ˊ" || character == "ˇ" || character == "ˋ" || character == "˙" || character == "ˉ";
}

}  // namespace

std::vector<std::string> Utf8Chars(const std::string& text) {
  std::vector<std::string> chars;
  size_t index = 0;
  unsigned codepoint = 0;
  std::string raw;
  while (DecodeOne(text, index, codepoint, raw)) chars.push_back(raw);
  return chars;
}

bool IsHanChar(const std::string& character) {
  size_t index = 0;
  unsigned codepoint = 0;
  std::string raw;
  if (!DecodeOne(character, index, codepoint, raw) || index != character.size()) return false;
  return (codepoint >= 0x3400 && codepoint <= 0x4DBF) || (codepoint >= 0x4E00 && codepoint <= 0x9FFF) ||
         (codepoint >= 0xF900 && codepoint <= 0xFAFF) || (codepoint >= 0x20000 && codepoint <= 0x2FA1F) ||
         (codepoint >= 0x30000 && codepoint <= 0x3347F);
}

bool IsHanOnly(const std::string& text) {
  const auto chars = Utf8Chars(text);
  if (chars.empty()) return false;
  for (const auto& character : chars) {
    if (!IsHanChar(character)) return false;
  }
  return true;
}

std::string StripTone(const std::string& reading) {
  std::string out;
  for (const auto& character : Utf8Chars(reading)) {
    if (!IsToneMark(character)) out += character;
  }
  return out;
}

bool HasTone(const std::string& reading) {
  for (const auto& character : Utf8Chars(reading)) {
    if (character == "ˊ" || character == "ˇ" || character == "ˋ" || character == "˙") return true;
  }
  return false;
}

std::string DisplayReading(const std::string& reading) {
  if (reading.empty()) return {};
  if (HasTone(reading)) {
    std::string out;
    for (const auto& character : Utf8Chars(reading)) {
      if (character != "ˉ") out += character;
    }
    return out;
  }
  return StripTone(reading) + "ˉ";
}

std::wstring Utf8ToWide(const std::string& text) {
  if (text.empty()) return {};
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring wide(length, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), wide.data(), length);
  return wide;
}

int Utf16Length(const std::string& text) { return static_cast<int>(Utf8ToWide(text).size()); }

int Utf16Offset(const std::string& text, int codePointOffset) {
  if (codePointOffset <= 0) return 0;
  const auto chars = Utf8Chars(text);
  std::string prefix;
  const int limit = std::min(codePointOffset, static_cast<int>(chars.size()));
  for (int i = 0; i < limit; ++i) prefix += chars[static_cast<size_t>(i)];
  return Utf16Length(prefix);
}

std::string WideToUtf8(const std::wstring& text) {
  if (text.empty()) return {};
  const int length =
      WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
  std::string utf8(length, '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), utf8.data(), length, nullptr, nullptr);
  return utf8;
}

}  // namespace HsiaoHua
