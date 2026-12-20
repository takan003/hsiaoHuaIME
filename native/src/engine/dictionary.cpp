#include "dictionary.h"

#include "macros.h"
#include "utf8.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <fstream>

namespace wanyung {
namespace {

class Reader {
 public:
  explicit Reader(std::vector<char> bytes) : bytes_(std::move(bytes)) {}

  bool ReadU16(uint16_t& value) {
    if (offset_ + 2 > bytes_.size()) return false;
    value = static_cast<uint16_t>(static_cast<unsigned char>(bytes_[offset_]) |
                                 (static_cast<unsigned char>(bytes_[offset_ + 1]) << 8));
    offset_ += 2;
    return true;
  }

  bool ReadU32(uint32_t& value) {
    if (offset_ + 4 > bytes_.size()) return false;
    value = static_cast<uint32_t>(static_cast<unsigned char>(bytes_[offset_])) |
            (static_cast<uint32_t>(static_cast<unsigned char>(bytes_[offset_ + 1])) << 8) |
            (static_cast<uint32_t>(static_cast<unsigned char>(bytes_[offset_ + 2])) << 16) |
            (static_cast<uint32_t>(static_cast<unsigned char>(bytes_[offset_ + 3])) << 24);
    offset_ += 4;
    return true;
  }

  bool ReadString(std::string& value) {
    uint16_t length = 0;
    if (!ReadU16(length) || offset_ + length > bytes_.size()) return false;
    value.assign(bytes_.data() + offset_, bytes_.data() + offset_ + length);
    offset_ += length;
    return true;
  }

  bool ReadBytes(char* dest, size_t length) {
    if (offset_ + length > bytes_.size()) return false;
    std::copy(bytes_.begin() + static_cast<std::ptrdiff_t>(offset_),
              bytes_.begin() + static_cast<std::ptrdiff_t>(offset_ + length), dest);
    offset_ += length;
    return true;
  }

 private:
  std::vector<char> bytes_;
  size_t offset_ = 0;
};

bool ReadListMap(Reader& reader, std::unordered_map<std::string, std::vector<std::string>>& out) {
  uint32_t count = 0;
  if (!reader.ReadU32(count)) return false;
  out.reserve(count);
  for (uint32_t i = 0; i < count; ++i) {
    std::string key;
    uint16_t n = 0;
    if (!reader.ReadString(key) || !reader.ReadU16(n)) return false;
    std::vector<std::string> values;
    values.reserve(n);
    for (uint16_t j = 0; j < n; ++j) {
      std::string value;
      if (!reader.ReadString(value)) return false;
      values.push_back(std::move(value));
    }
    out.emplace(std::move(key), std::move(values));
  }
  return true;
}

bool ReadFreqMap(Reader& reader, std::unordered_map<std::string, uint32_t>& out) {
  uint32_t count = 0;
  if (!reader.ReadU32(count)) return false;
  out.reserve(count);
  for (uint32_t i = 0; i < count; ++i) {
    std::string key;
    uint32_t value = 0;
    if (!reader.ReadString(key) || !reader.ReadU32(value)) return false;
    out.emplace(std::move(key), value);
  }
  return true;
}

bool ReadStringMap(Reader& reader, std::unordered_map<std::string, std::string>& out) {
  uint32_t count = 0;
  if (!reader.ReadU32(count)) return false;
  out.reserve(count);
  for (uint32_t i = 0; i < count; ++i) {
    std::string key;
    std::string value;
    if (!reader.ReadString(key) || !reader.ReadString(value)) return false;
    out.emplace(std::move(key), std::move(value));
  }
  return true;
}

std::string Join(const std::vector<std::string>& parts, char separator) {
  std::string out;
  for (size_t i = 0; i < parts.size(); ++i) {
    if (i) out.push_back(separator);
    out += parts[i];
  }
  return out;
}

}  // namespace

bool Dictionary::Load(const std::wstring& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) return false;
  std::vector<char> bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
  Reader reader(std::move(bytes));
  char magic[8] = {};
  uint32_t version = 0;
  if (!reader.ReadBytes(magic, 8) || std::string(magic, magic + 8) != "WYNGDICT" || !reader.ReadU32(version) ||
      version != 1) {
    return false;
  }
  if (!ReadListMap(reader, charsExact_) || !ReadListMap(reader, charsToneless_) || !ReadListMap(reader, phrasesExact_) ||
      !ReadListMap(reader, phrasesToneless_) || !ReadFreqMap(reader, freq_) || !ReadFreqMap(reader, charFreq_) ||
      !ReadFreqMap(reader, bigram_) || !ReadStringMap(reader, heterophony_)) {
    return false;
  }

  double freqSum = 0;
  for (const auto& item : freq_) freqSum += item.second;
  totalFreq_ = freqSum + static_cast<double>(freq_.size());
  if (totalFreq_ < 1) totalFreq_ = 1;

  double charSum = 0;
  for (const auto& item : charFreq_) charSum += item.second;
  totalChars_ = charSum + 1;
  vocabSize_ = std::max<double>(static_cast<double>(charFreq_.size()), 1);
  return true;
}

void Dictionary::Learn(const std::string& text) { userFreq_[text] += 8; }

std::vector<std::string> Dictionary::LookupChars(const std::string& reading, bool loose) const {
  if (reading.empty()) return {};
  if (!loose && (HasTone(reading) || charsExact_.count(reading))) {
    const auto exact = charsExact_.find(reading);
    if (exact != charsExact_.end() && !exact->second.empty()) return exact->second;
  }
  const auto toneless = charsToneless_.find(StripTone(reading));
  if (toneless != charsToneless_.end()) return toneless->second;
  const auto exact = charsExact_.find(reading);
  if (exact != charsExact_.end()) return exact->second;
  return {};
}

std::vector<std::string> Dictionary::LookupPhrases(const std::vector<std::string>& readings, bool loose) const {
  if (readings.empty()) return {};
  if (readings.size() == 1) return LookupChars(readings[0], loose);
  const std::string exactKey = Join(readings, '-');
  std::vector<std::string> stripped;
  stripped.reserve(readings.size());
  bool allExact = true;
  for (const auto& reading : readings) {
    stripped.push_back(StripTone(reading));
    if (!HasTone(reading) && !charsExact_.count(reading)) allExact = false;
  }
  const std::string looseKey = Join(stripped, '-');
  if (!loose && allExact) {
    const auto exact = phrasesExact_.find(exactKey);
    if (exact != phrasesExact_.end() && !exact->second.empty()) return exact->second;
  }
  const auto looseFound = phrasesToneless_.find(looseKey);
  if (looseFound != phrasesToneless_.end()) return looseFound->second;
  const auto exact = phrasesExact_.find(exactKey);
  if (exact != phrasesExact_.end()) return exact->second;
  return {};
}

double Dictionary::Score(const std::string& text, const std::string& reading) const {
  const auto freq = freq_.find(text);
  const uint32_t rawFreq = freq == freq_.end() ? 0 : freq->second;
  const auto user = userFreq_.find(text);
  const int userBoost = user == userFreq_.end() ? 0 : user->second;
  double score = std::log((rawFreq + 1) / totalFreq_) + userBoost / 12.0;
  const auto hetero = heterophony_.find(text);
  if (!reading.empty() && hetero != heterophony_.end() && hetero->second == reading) score += 0.35;
  if (text.rfind("MACRO@", 0) == 0) score += 0.8;
  return score;
}

double Dictionary::CharLogProb(const std::string& prev, const std::string& current) const {
  const auto found = charFreq_.find(current);
  const double count = found == charFreq_.end() ? 0 : found->second;
  const double unigram = (count + 1) / (totalChars_ + vocabSize_);
  if (prev.empty()) return std::log(unigram);
  const auto bigram = bigram_.find(prev + "\t" + current);
  const double bigramCount = bigram == bigram_.end() ? 0 : bigram->second;
  const auto prevFound = charFreq_.find(prev);
  const double prevCount = prevFound == charFreq_.end() ? 0 : prevFound->second;
  const double conditional = (bigramCount + 0.05) / (prevCount + 5);
  return std::log(0.82 * conditional + 0.18 * unigram);
}

double Dictionary::SequenceScore(const std::string& prev, const std::string& text) const {
  double score = 0;
  std::string cursor = prev;
  for (const auto& character : Utf8Chars(text)) {
    score += CharLogProb(cursor, character);
    cursor = character;
  }
  return score;
}

std::vector<Candidate> Dictionary::CandidatesFor(const std::vector<std::string>& readings, bool loose) const {
  const std::string reading = Join(readings, ' ');
  std::vector<Candidate> items;
  std::unordered_map<std::string, bool> seen;
  const auto source = readings.size() == 1 ? LookupChars(readings[0], loose) : LookupPhrases(readings, loose);

  auto push = [&](const std::string& raw) {
    const std::string text = raw.rfind("MACRO@", 0) == 0 ? ExpandMacro(raw) : raw;
    if (text.empty() || seen[text]) return;
    seen[text] = true;
    items.push_back(Candidate{text, reading, Score(raw, readings.empty() ? "" : readings[0])});
  };

  for (const auto& raw : source) push(raw);
  if (readings.size() == 1) {
    for (const auto& text : LookupChars(readings[0], loose)) {
      if (seen[text]) continue;
      seen[text] = true;
      items.push_back(Candidate{text, reading, Score(text, readings[0])});
    }
  }

  std::sort(items.begin(), items.end(), [](const Candidate& left, const Candidate& right) {
    if (left.score != right.score) return left.score > right.score;
    return CompareStringEx(L"zh-Hant", 0, Utf8ToWide(left.text).c_str(), -1, Utf8ToWide(right.text).c_str(), -1, nullptr,
                           nullptr, 0) < CSTR_EQUAL;
  });
  return items;
}

}  // namespace wanyung
