#include "dictionary.h"

#include "macros.h"
#include "profile.h"
#include "utf8.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <unordered_set>

namespace HsiaoHua {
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

std::vector<std::string> SplitPhraseReading(const std::string& reading) {
  std::vector<std::string> parts;
  std::string current;
  for (char ch : reading) {
    if (ch == '-' || ch == ' ') {
      if (!current.empty()) parts.push_back(current);
      current.clear();
    } else {
      current.push_back(ch);
    }
  }
  if (!current.empty()) parts.push_back(current);
  return parts;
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
      (version != 1 && version != 2)) {
    return false;
  }
  if (!ReadListMap(reader, charsExact_) || !ReadListMap(reader, charsToneless_) || !ReadListMap(reader, phrasesExact_) ||
      !ReadListMap(reader, phrasesToneless_) || !ReadFreqMap(reader, freq_) || !ReadFreqMap(reader, charFreq_) ||
      !ReadFreqMap(reader, bigram_) || !ReadStringMap(reader, heterophony_)) {
    return false;
  }
  if (version >= 2 && (!ReadFreqMap(reader, charExactFreq_) || !ReadFreqMap(reader, charBaseFreq_))) {
    return false;
  }

  double freqSum = 0;
  for (const auto& item : freq_) freqSum += item.second;
  baseTotalFreq_ = freqSum + static_cast<double>(freq_.size());
  if (baseTotalFreq_ < 1) baseTotalFreq_ = 1;
  totalFreq_ = baseTotalFreq_;

  double charSum = 0;
  for (const auto& item : charFreq_) charSum += item.second;
  totalChars_ = charSum + 1;
  vocabSize_ = std::max<double>(static_cast<double>(charFreq_.size()), 1);
  ReloadUserData();
  return true;
}

void Dictionary::Learn(const std::string& text) { userFreq_[text] += 8; }

namespace {
void ApplyPersonalTotal(double baseTotal, const std::unordered_map<std::string, int>& personal, const ImeSettings& settings,
                        double& total) {
  double added = 0;
  for (const auto& item : personal) added += std::max(0, item.second);
  double mcb = std::max(0, std::min(100, settings.mcbWeight)) / 100.0;
  double mine = std::max(0, std::min(100, settings.mineWeight)) / 100.0;
  if (mcb == 0 && mine == 0) mcb = 1;
  total = baseTotal * mcb + (baseTotal + added) * mine;
  if (total < 1) total = 1;
}

double BlendedFreq(uint32_t base, int added, const ImeSettings& settings) {
  double mcb = std::max(0, std::min(100, settings.mcbWeight)) / 100.0;
  double mine = std::max(0, std::min(100, settings.mineWeight)) / 100.0;
  if (mcb == 0 && mine == 0) mcb = 1;
  return base * mcb + (base + std::max(0, added)) * mine;
}
}  // namespace

void Dictionary::NoteUse(const std::string& text) {
  if (!personalFreqEnabled_ || text.empty()) return;
  personalFreq_[text] += 1;
  personalDirty_ = true;
  ApplyPersonalTotal(baseTotalFreq_, personalFreq_, settings_, totalFreq_);
}

void Dictionary::FlushUserFreq() {
  if (!personalFreqEnabled_ || !personalDirty_) return;
  if (!SaveUserFreq(personalFreq_)) return;
  personalDirty_ = false;
  userStamp_ = UserDataStamp();
  if (userStamp_ == 0) userStamp_ = 1;
}

void Dictionary::SetPersonalFreqEnabled(bool enabled) {
  personalFreqEnabled_ = enabled;
  if (enabled) return;
  personalFreq_.clear();
  personalDirty_ = false;
  totalFreq_ = baseTotalFreq_;
}

void Dictionary::ReloadUserData() {
  if (personalDirty_) FlushUserFreq();
  const unsigned long long stamp = UserDataStamp();
  if (stamp == userStamp_ && userStamp_ != 0) return;
  userStamp_ = stamp == 0 ? 1 : stamp;
  LoadSettings(settings_);
  LoadCustomPhrases(custom_);
  LoadHabits(habits_);
  if (personalFreqEnabled_) LoadUserFreq(personalFreq_);
  else personalFreq_.clear();
  ApplyPersonalTotal(baseTotalFreq_, personalFreq_, settings_, totalFreq_);
}

void Dictionary::Remember(const std::string& reading, const std::string& text) {
  if (settings_.candidateHabit) habits_.chars[reading][text] += 1;
  if (settings_.associationHabit && Utf8Chars(text).size() > 1) habits_.phrases[text] += 1;
  if (settings_.customHabit) {
    for (const auto& phrase : custom_) {
      if (phrase.text == text) habits_.custom[text] += 1;
    }
  }
  if (settings_.candidateHabit || settings_.associationHabit || settings_.customHabit) SaveHabits(habits_);
}

bool Dictionary::HasEmoji(const std::string& text) const {
  for (const auto& character : Utf8Chars(text)) {
    const std::wstring wide = Utf8ToWide(character);
    if (wide.empty()) continue;
    unsigned code = wide[0];
    if (wide.size() >= 2 && wide[0] >= 0xD800 && wide[0] <= 0xDBFF) {
      code = 0x10000 + ((wide[0] - 0xD800) << 10) + (wide[1] - 0xDC00);
    }
    if ((code >= 0x1F000 && code <= 0x1FAFF) || (code >= 0x2600 && code <= 0x27BF) || (code >= 0x2300 && code <= 0x23FF) ||
        code == 0x200D || code == 0xFE0F || code == 0x20E3) {
      return true;
    }
  }
  return false;
}

bool Dictionary::InBig5(const std::string& character) const {
  const std::wstring wide = Utf8ToWide(character);
  if (wide.empty()) return false;
  BOOL used = FALSE;
  char bytes[8] = {};
  const int written = WideCharToMultiByte(950, WC_NO_BEST_FIT_CHARS, wide.c_str(), static_cast<int>(wide.size()), bytes,
                                          static_cast<int>(sizeof(bytes)), nullptr, &used);
  return written > 0 && !used;
}

bool Dictionary::IsRareText(const std::string& text) const {
  for (const auto& character : Utf8Chars(text)) {
    if (IsHanChar(character) && !InBig5(character)) return true;
  }
  return false;
}

std::vector<std::string> Dictionary::LookupChars(const std::string& reading, bool loose) const {
  if (reading.empty()) return {};
  if (!loose && HasTone(reading)) {
    const auto exact = charsExact_.find(reading);
    if (exact != charsExact_.end()) return exact->second;
    return {};
  }
  if (!loose && charsExact_.count(reading)) {
    const auto exact = charsExact_.find(reading);
    if (exact != charsExact_.end() && !exact->second.empty()) return exact->second;
  }
  const auto toneless = charsToneless_.find(StripTone(reading));
  if (toneless != charsToneless_.end()) return toneless->second;
  const auto exact = charsExact_.find(reading);
  if (exact != charsExact_.end()) return exact->second;
  return {};
}

bool Dictionary::MatchesMarkedTones(const std::string& text, const std::vector<std::string>& readings, bool loose) const {
  const auto chars = Utf8Chars(text);
  if (chars.size() != readings.size()) return true;
  for (size_t i = 0; i < readings.size(); ++i) {
    const std::string& reading = readings[i];
    if (HasTone(reading)) {
      const auto exact = charsExact_.find(reading);
      if (exact == charsExact_.end()) return false;
      if (std::find(exact->second.begin(), exact->second.end(), chars[i]) == exact->second.end()) return false;
      continue;
    }
    // Unmarked / ˉ is 陰平. Strict mode must not accept ㄒㄧㄢˊ as ㄒㄧㄢˉ.
    if (loose) continue;
    const std::string base = StripTone(reading);
    auto exact = charsExact_.find(base);
    if (exact == charsExact_.end()) exact = charsExact_.find(reading);
    if (exact == charsExact_.end() || exact->second.empty()) continue;
    if (std::find(exact->second.begin(), exact->second.end(), chars[i]) == exact->second.end()) return false;
  }
  return true;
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
    if (!HasTone(reading) && !charsExact_.count(StripTone(reading)) && !charsExact_.count(reading)) allExact = false;
  }
  const std::string looseKey = Join(stripped, '-');
  std::vector<std::string> found;
  if (!loose && allExact) {
    const auto exact = phrasesExact_.find(exactKey);
    if (exact != phrasesExact_.end() && !exact->second.empty()) found = exact->second;
  }
  if (found.empty()) {
    const auto looseFound = phrasesToneless_.find(looseKey);
    if (looseFound != phrasesToneless_.end()) found = looseFound->second;
    else {
      const auto exact = phrasesExact_.find(exactKey);
      if (exact != phrasesExact_.end()) found = exact->second;
    }
  }
  const std::string joined = Join(readings, ' ');
  std::vector<std::string> strippedJoin;
  for (const auto& reading : readings) strippedJoin.push_back(StripTone(reading));
  const std::string looseJoined = Join(strippedJoin, ' ');
  std::vector<std::string> extra;
  for (const auto& phrase : custom_) {
    if (phrase.reading == joined) extra.push_back(phrase.text);
    else if (loose) {
      std::string toneless;
      std::string current;
      for (char ch : phrase.reading) {
        if (ch == ' ') {
          if (!toneless.empty()) toneless.push_back(' ');
          toneless += StripTone(current);
          current.clear();
        } else {
          current.push_back(ch);
        }
      }
      if (!current.empty()) {
        if (!toneless.empty()) toneless.push_back(' ');
        toneless += StripTone(current);
      }
      if (toneless == looseJoined) extra.push_back(phrase.text);
    }
  }
  extra.insert(extra.end(), found.begin(), found.end());
  std::vector<std::string> matched;
  for (const auto& text : extra) {
    if (MatchesMarkedTones(text, readings, loose)) matched.push_back(text);
  }
  return matched;
}

double Dictionary::ScoreForConversion(const std::string& text, const std::string& reading, bool loose) const {
  const bool single = Utf8Chars(text).size() == 1;
  uint32_t rawFreq = 0;
  bool foundReadingFreq = false;
  if (single && !reading.empty()) {
    const std::string baseKey = text + "\t" + StripTone(reading);
    if (!loose) {
      const auto exact = charExactFreq_.find(text + "\t" + reading);
      if (exact != charExactFreq_.end()) {
        rawFreq = exact->second;
        foundReadingFreq = true;
      }
    }
    if (!foundReadingFreq) {
      const auto base = charBaseFreq_.find(baseKey);
      if (base != charBaseFreq_.end()) {
        rawFreq = base->second;
        foundReadingFreq = true;
      }
    }
  }
  if (!foundReadingFreq) {
    const auto freq = freq_.find(text);
    rawFreq = freq == freq_.end() ? 0 : freq->second;
  }
  const auto personal = personalFreq_.find(text);
  const int personalFreq = personal == personalFreq_.end() ? 0 : personal->second;
  const auto user = userFreq_.find(text);
  const int userBoost = user == userFreq_.end() ? 0 : user->second;
  double score = std::log((BlendedFreq(rawFreq, personalFreq, settings_) + 1) / totalFreq_) + userBoost / 12.0;
  const auto hetero = heterophony_.find(text);
  if (!reading.empty() && hetero != heterophony_.end() && hetero->second == reading) score += 0.35;
  if (loose && single && !HasTone(reading)) {
    const auto exact = charsExact_.find(reading);
    if (exact != charsExact_.end() &&
        std::find(exact->second.begin(), exact->second.end(), text) != exact->second.end()) {
      score += 1.0;
    }
  }
  if (text.rfind("MACRO@", 0) == 0) score += 0.8;
  for (const auto& phrase : custom_) {
    if (phrase.text == text) score += 1.2;
  }
  return score;
}

double Dictionary::ReadingLogProb(const std::string& text, const std::string& reading, bool loose) const {
  uint32_t rawFreq = 0;
  bool foundReadingFreq = false;
  if (Utf8Chars(text).size() == 1 && !reading.empty()) {
    if (!loose) {
      const auto exact = charExactFreq_.find(text + "\t" + reading);
      if (exact != charExactFreq_.end()) {
        rawFreq = exact->second;
        foundReadingFreq = true;
      }
    }
    if (!foundReadingFreq) {
      const auto base = charBaseFreq_.find(text + "\t" + StripTone(reading));
      if (base != charBaseFreq_.end()) {
        rawFreq = base->second;
        foundReadingFreq = true;
      }
    }
  }
  if (!foundReadingFreq) {
    const auto freq = freq_.find(text);
    rawFreq = freq == freq_.end() ? 0 : freq->second;
  }
  return std::log((static_cast<double>(rawFreq) + 1) / (totalChars_ + vocabSize_));
}

double Dictionary::HabitBonus(const std::string& text, const std::string& reading, double weight) const {
  int count = 0;
  if (settings_.candidateHabit) {
    const auto bucket = habits_.chars.find(reading);
    if (bucket != habits_.chars.end()) {
      const auto hit = bucket->second.find(text);
      if (hit != bucket->second.end()) count += hit->second;
    }
  }
  if (settings_.associationHabit) {
    const auto hit = habits_.phrases.find(text);
    if (hit != habits_.phrases.end()) count += hit->second;
  }
  if (settings_.customHabit) {
    const auto hit = habits_.custom.find(text);
    if (hit != habits_.custom.end()) count += hit->second;
  }
  return count * weight;
}

double Dictionary::CharHabitBonus(const std::string& text, const std::vector<std::string>& readings, double weight) const {
  if (!settings_.candidateHabit) return 0.0;
  const auto chars = Utf8Chars(text);
  if (chars.size() <= 1 || chars.size() != readings.size()) return 0.0;
  int count = 0;
  for (size_t i = 0; i < chars.size(); ++i) {
    const auto bucket = habits_.chars.find(readings[i]);
    if (bucket == habits_.chars.end()) continue;
    const auto hit = bucket->second.find(chars[i]);
    if (hit != bucket->second.end()) count += hit->second;
  }
  return count * weight;
}

double Dictionary::Score(const std::string& text, const std::string& reading, bool loose) const {
  return ScoreForConversion(text, reading, loose) + HabitBonus(text, reading);
}

double Dictionary::CharLogProb(const std::string& prev, const std::string& current) const {
  return CharLogProbFor(prev, current, "");
}

double Dictionary::CharLogProbFor(const std::string& prev, const std::string& current, const std::string& reading,
                                  bool loose) const {
  uint32_t rawFreq = 0;
  bool foundReadingFreq = false;
  if (Utf8Chars(current).size() == 1 && !reading.empty()) {
    if (!loose) {
      const auto exact = charExactFreq_.find(current + "\t" + reading);
      if (exact != charExactFreq_.end()) {
        rawFreq = exact->second;
        foundReadingFreq = true;
      }
    }
    if (!foundReadingFreq) {
      const auto base = charBaseFreq_.find(current + "\t" + StripTone(reading));
      if (base != charBaseFreq_.end()) {
        rawFreq = base->second;
        foundReadingFreq = true;
      }
    }
  }
  if (!foundReadingFreq) {
    const auto found = charFreq_.find(current);
    rawFreq = found == charFreq_.end() ? 0 : found->second;
  }
  const double unigram = (static_cast<double>(rawFreq) + 1) / (totalChars_ + vocabSize_);
  if (prev.empty()) return std::log(unigram);
  const auto bigram = bigram_.find(prev + "\t" + current);
  const double bigramCount = bigram == bigram_.end() ? 0 : bigram->second;
  const auto prevFound = charFreq_.find(prev);
  const double prevCount = prevFound == charFreq_.end() ? 0 : prevFound->second;
  const double raw = (bigramCount + 0.05) / (prevCount + 5);
  const double conditional = bigramCount == 0 ? std::min(raw, unigram) : raw;
  return std::log(0.82 * conditional + 0.18 * unigram);
}

double Dictionary::SequenceScore(const std::string& prev, const std::string& text,
                                 const std::vector<std::string>& readings, bool loose) const {
  double score = 0;
  std::string cursor = prev;
  size_t index = 0;
  for (const auto& character : Utf8Chars(text)) {
    const std::string reading = index < readings.size() ? readings[index] : "";
    score += CharLogProbFor(cursor, character, reading, loose);
    cursor = character;
    index += 1;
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
    if (!settings_.emoji && HasEmoji(text)) return;
    seen[text] = true;
    items.push_back(Candidate{text, reading, Score(raw, reading, loose)});
  };

  for (const auto& raw : source) push(raw);
  if (readings.size() == 1) {
    for (const auto& text : LookupChars(readings[0], loose)) {
      if (seen[text]) continue;
      if (!settings_.emoji && HasEmoji(text)) continue;
      seen[text] = true;
      items.push_back(Candidate{text, reading, Score(text, reading, loose)});
    }
  }

  std::sort(items.begin(), items.end(), [](const Candidate& left, const Candidate& right) {
    if (left.score != right.score) return left.score > right.score;
    return CompareStringEx(L"zh-Hant", 0, Utf8ToWide(left.text).c_str(), -1, Utf8ToWide(right.text).c_str(), -1, nullptr,
                           nullptr, 0) < CSTR_EQUAL;
  });
  if (!settings_.rareChars) {
    std::stable_partition(items.begin(), items.end(), [&](const Candidate& item) { return !IsRareText(item.text); });
  }
  return items;
}

void Dictionary::EnsurePhraseIndex() const {
  if (phraseIndexReady_) return;
  phrasesByHead_.clear();
  phraseTexts_.clear();
  auto add = [&](const std::string& raw, const std::string& reading) {
    const std::string text = raw.rfind("MACRO@", 0) == 0 ? ExpandMacro(raw) : raw;
    const auto chars = Utf8Chars(text);
    if (chars.size() < 2 || !IsHanOnly(text) || phraseTexts_.count(text)) return;
    phraseTexts_.insert(text);
    std::string normalized = reading;
    for (char& ch : normalized) {
      if (ch == '-') ch = ' ';
    }
    phrasesByHead_[chars.front()].push_back({text, normalized});
  };
  for (const auto& item : phrasesExact_) {
    for (const auto& text : item.second) add(text, item.first);
  }
  phraseIndexReady_ = true;
}

int Dictionary::PhraseFrequency(const std::string& text) const {
  const auto hit = freq_.find(text);
  return hit == freq_.end() ? 0 : static_cast<int>(hit->second);
}

bool Dictionary::HasPhrase(const std::string& text) const {
  EnsurePhraseIndex();
  if (phraseTexts_.count(text)) return true;
  for (const auto& item : custom_) {
    if (item.text == text) return true;
  }
  return false;
}

std::vector<Candidate> Dictionary::Associate(const std::string& seed) const {
  EnsurePhraseIndex();
  const auto seedChars = Utf8Chars(seed);
  if (seedChars.empty()) return {};
  std::vector<Candidate> items;
  std::unordered_set<std::string> seen;
  auto consider = [&](const std::string& text, const std::string& reading) {
    const auto chars = Utf8Chars(text);
    if (chars.size() <= seedChars.size() || text.rfind(seed, 0) != 0 || seen.count(text)) return;
    if (!IsHanOnly(text)) return;
    if (!settings_.emoji && HasEmoji(text)) return;
    seen.insert(text);
    items.push_back(Candidate{text, reading, Score(text, reading)});
  };
  const auto bucket = phrasesByHead_.find(seedChars.front());
  if (bucket != phrasesByHead_.end()) {
    for (const auto& entry : bucket->second) consider(entry.first, entry.second);
  }
  for (const auto& item : custom_) consider(item.text, item.reading);
  std::sort(items.begin(), items.end(), [](const Candidate& left, const Candidate& right) {
    if (left.score != right.score) return left.score > right.score;
    return CompareStringEx(L"zh-Hant", 0, Utf8ToWide(left.text).c_str(), -1, Utf8ToWide(right.text).c_str(), -1, nullptr,
                           nullptr, 0) < CSTR_EQUAL;
  });
  if (!settings_.rareChars) {
    std::stable_partition(items.begin(), items.end(), [&](const Candidate& item) { return !IsRareText(item.text); });
  }
  return items;
}

}  // namespace HsiaoHua
