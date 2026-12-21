#pragma once

#include "profile.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace wanyung {

struct Candidate {
  std::string text;
  std::string reading;
  double score = 0;
  int start = -1;
};

struct PhraseHint {
  std::string text;
  std::string reading;
};

struct Completion {
  std::string text;
  std::string reading;
  std::string remainder;
};

class Dictionary {
 public:
  bool Load(const std::wstring& path);

  void Learn(const std::string& text);
  void NoteUse(const std::string& text);
  void FlushUserFreq();
  void SetPersonalFreqEnabled(bool enabled);
  void ReloadUserData();
  void Remember(const std::string& reading, const std::string& text);
  std::string PreferredChar(const std::string& reading) const;
  const ImeSettings& Settings() const { return settings_; }
  std::vector<std::string> LookupChars(const std::string& reading, bool loose) const;
  std::vector<std::string> LookupPhrases(const std::vector<std::string>& readings, bool loose) const;
  double Score(const std::string& text, const std::string& reading) const;
  double SequenceScore(const std::string& prev, const std::string& text) const;
  double CharLogProb(const std::string& prev, const std::string& current) const;
  std::vector<Candidate> CandidatesFor(const std::vector<std::string>& readings, bool loose) const;
  Completion SuggestCompletion(const std::string& prefix, const std::vector<std::string>& readings,
                               const std::vector<bool>& loose) const;

 private:
  bool HasEmoji(const std::string& text) const;
  bool IsRareText(const std::string& text) const;
  bool InBig5(const std::string& character) const;
  bool MatchesMarkedTones(const std::string& text, const std::vector<std::string>& readings) const;
  void BuildPrefixIndex();

  std::unordered_map<std::string, std::vector<std::string>> charsExact_;
  std::unordered_map<std::string, std::vector<std::string>> charsToneless_;
  std::unordered_map<std::string, std::vector<std::string>> phrasesExact_;
  std::unordered_map<std::string, std::vector<std::string>> phrasesToneless_;
  std::unordered_map<std::string, uint32_t> freq_;
  std::unordered_map<std::string, uint32_t> charFreq_;
  std::unordered_map<std::string, uint32_t> bigram_;
  std::unordered_map<std::string, std::string> heterophony_;
  std::unordered_map<std::string, int> userFreq_;
  std::unordered_map<std::string, int> personalFreq_;
  ImeSettings settings_;
  UserHabits habits_;
  std::vector<CustomPhrase> custom_;
  std::unordered_map<std::string, std::vector<PhraseHint>> prefixIndex_;
  unsigned long long userStamp_ = 0;
  bool personalFreqEnabled_ = true;
  bool personalDirty_ = false;
  double baseTotalFreq_ = 1;
  double totalFreq_ = 1;
  double totalChars_ = 1;
  double vocabSize_ = 1;
};

}  // namespace wanyung
