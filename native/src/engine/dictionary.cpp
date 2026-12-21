#include "dictionary.h"

#include "macros.h"
#include "profile.h"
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

bool ReadingsFit(const std::vector<std::string>& slotReadings, const std::vector<std::string>& phraseReadings,
                 const std::vector<bool>& loose) {
  for (size_t i = 0; i < slotReadings.size(); ++i) {
    const std::string& slot = slotReadings[i];
    const std::string phrase = i < phraseReadings.size() ? phraseReadings[i] : "";
    if (slot.empty() || phrase.empty()) continue;
    const bool looseSlot = i < loose.size() && loose[i];
    if (looseSlot || !HasTone(slot)) {
      if (StripTone(slot) != StripTone(phrase)) return false;
    } else if (slot != phrase) {
      return false;
    }
  }
  return true;
}

std::string JoinChars(const std::vector<std::string>& chars, size_t start) {
  std::string out;
  for (size_t i = start; i < chars.size(); ++i) out += chars[i];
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
  baseTotalFreq_ = freqSum + static_cast<double>(freq_.size());
  if (baseTotalFreq_ < 1) baseTotalFreq_ = 1;
  totalFreq_ = baseTotalFreq_;

  double charSum = 0;
  for (const auto& item : charFreq_) charSum += item.second;
  totalChars_ = charSum + 1;
  vocabSize_ = std::max<double>(static_cast<double>(charFreq_.size()), 1);
  ReloadUserData();
  BuildPrefixIndex();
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

std::string Dictionary::PreferredChar(const std::string& reading) const {
  if (!settings_.candidateHabit) return {};
  const auto bucket = habits_.chars.find(reading);
  if (bucket == habits_.chars.end()) return {};
  std::string best;
  int count = 0;
  for (const auto& item : bucket->second) {
    if (Utf8Chars(item.first).size() != 1 || item.second < count) continue;
    if (item.second > count || (item.second == count && item.first < best)) {
      best = item.first;
      count = item.second;
    }
  }
  return best;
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

bool Dictionary::MatchesMarkedTones(const std::string& text, const std::vector<std::string>& readings) const {
  const auto chars = Utf8Chars(text);
  if (chars.size() != readings.size()) return true;
  for (size_t i = 0; i < readings.size(); ++i) {
    if (!HasTone(readings[i])) continue;
    const auto exact = charsExact_.find(readings[i]);
    if (exact == charsExact_.end()) return false;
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
    if (!HasTone(reading) && !charsExact_.count(reading)) allExact = false;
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
    if (MatchesMarkedTones(text, readings)) matched.push_back(text);
  }
  return matched;
}

double Dictionary::Score(const std::string& text, const std::string& reading) const {
  const auto freq = freq_.find(text);
  const uint32_t rawFreq = freq == freq_.end() ? 0 : freq->second;
  const auto personal = personalFreq_.find(text);
  const int personalFreq = personal == personalFreq_.end() ? 0 : personal->second;
  const auto user = userFreq_.find(text);
  const int userBoost = user == userFreq_.end() ? 0 : user->second;
  double score = std::log((BlendedFreq(rawFreq, personalFreq, settings_) + 1) / totalFreq_) + userBoost / 12.0;
  const auto hetero = heterophony_.find(text);
  if (!reading.empty() && hetero != heterophony_.end() && hetero->second == reading) score += 0.35;
  if (text.rfind("MACRO@", 0) == 0) score += 0.8;
  if (settings_.candidateHabit) {
    const auto bucket = habits_.chars.find(reading);
    if (bucket != habits_.chars.end()) {
      const auto hit = bucket->second.find(text);
      if (hit != bucket->second.end()) score += hit->second * 4;
    }
  }
  if (settings_.associationHabit) {
    const auto hit = habits_.phrases.find(text);
    if (hit != habits_.phrases.end()) score += hit->second * 4;
  }
  if (settings_.customHabit) {
    const auto hit = habits_.custom.find(text);
    if (hit != habits_.custom.end()) score += hit->second * 4;
  }
  for (const auto& phrase : custom_) {
    if (phrase.text == text) score += 1.2;
  }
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
    if (!settings_.emoji && HasEmoji(text)) return;
    seen[text] = true;
    items.push_back(Candidate{text, reading, Score(raw, readings.empty() ? "" : readings[0])});
  };

  for (const auto& raw : source) push(raw);
  if (readings.size() == 1) {
    for (const auto& text : LookupChars(readings[0], loose)) {
      if (seen[text]) continue;
      if (!settings_.emoji && HasEmoji(text)) continue;
      seen[text] = true;
      items.push_back(Candidate{text, reading, Score(text, readings[0])});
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

void Dictionary::BuildPrefixIndex() {
  prefixIndex_.clear();
  for (const auto& entry : phrasesExact_) {
    for (const auto& raw : entry.second) {
      const std::string text = raw.rfind("MACRO@", 0) == 0 ? ExpandMacro(raw) : raw;
      const auto chars = Utf8Chars(text);
      if (chars.empty()) continue;
      prefixIndex_[chars.front()].push_back(PhraseHint{text, entry.first});
    }
  }
}

Completion Dictionary::SuggestCompletion(const std::string& prefix, const std::vector<std::string>& readings,
                                         const std::vector<bool>& loose) const {
  Completion best;
  const auto prefixChars = Utf8Chars(prefix);
  if (prefixChars.empty() || prefixChars.size() != readings.size()) return best;
  std::unordered_map<std::string, bool> seen;
  double bestScore = 0;
  size_t bestLength = 0;
  bool found = false;

  auto consider = [&](const std::string& text, const std::string& reading) {
    const auto chars = Utf8Chars(text);
    if (chars.size() <= prefixChars.size() || text.rfind(prefix, 0) != 0 || seen[text]) return;
    if (!IsHanOnly(text)) return;
    if (!settings_.emoji && HasEmoji(text)) return;
    if (!settings_.rareChars && IsRareText(text)) return;
    const auto phraseReadings = SplitPhraseReading(reading);
    if (phraseReadings.size() != chars.size() || !ReadingsFit(readings, phraseReadings, loose)) return;
    seen[text] = true;
    const double score = Score(text, phraseReadings.empty() ? "" : phraseReadings[0]);
    const bool better = !found || score > bestScore ||
                        (score == bestScore && chars.size() > bestLength) ||
                        (score == bestScore && chars.size() == bestLength &&
                         CompareStringEx(L"zh-Hant", 0, Utf8ToWide(text).c_str(), -1, Utf8ToWide(best.text).c_str(), -1,
                                         nullptr, nullptr, 0) < CSTR_EQUAL);
    if (!better) return;
    found = true;
    bestScore = score;
    bestLength = chars.size();
    best.text = text;
    best.reading = Join(phraseReadings, ' ');
    best.remainder = JoinChars(chars, prefixChars.size());
  };

  const auto indexed = prefixIndex_.find(prefixChars.front());
  if (indexed != prefixIndex_.end()) {
    for (const auto& item : indexed->second) consider(item.text, item.reading);
  }
  for (const auto& item : custom_) consider(item.text, item.reading);
  return best;
}

}  // namespace wanyung
