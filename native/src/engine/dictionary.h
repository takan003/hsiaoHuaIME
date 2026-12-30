#pragma once

#include "profile.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace HsiaoHua {

struct Candidate {
  std::string text;
  std::string reading;
  double score = 0;
  int start = -1;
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
  const ImeSettings& Settings() const { return settings_; }
  std::vector<std::string> LookupChars(const std::string& reading, bool loose) const;
  std::vector<std::string> LookupPhrases(const std::vector<std::string>& readings, bool loose) const;
  double Score(const std::string& text, const std::string& reading, bool loose = false) const;
  double ScoreForConversion(const std::string& text, const std::string& reading, bool loose = false) const;
  double HabitBonus(const std::string& text, const std::string& reading, double weight = 8.0) const;
  double CharHabitBonus(const std::string& text, const std::vector<std::string>& readings, double weight) const;
  bool IsRare(const std::string& text) const { return IsRareText(text); }
  double ReadingLogProb(const std::string& text, const std::string& reading, bool loose) const;
  double SequenceScore(const std::string& prev, const std::string& text, const std::vector<std::string>& readings = {},
                       bool loose = false) const;
  double CharLogProb(const std::string& prev, const std::string& current) const;
  double CharLogProbFor(const std::string& prev, const std::string& current, const std::string& reading,
                        bool loose = false) const;
  std::vector<Candidate> CandidatesFor(const std::vector<std::string>& readings, bool loose) const;
  bool HasPhrase(const std::string& text) const;
  int PhraseFrequency(const std::string& text) const;
  std::vector<Candidate> Associate(const std::string& seed) const;

 private:
  bool HasEmoji(const std::string& text) const;
  bool IsRareText(const std::string& text) const;
  bool InBig5(const std::string& character) const;
  bool MatchesMarkedTones(const std::string& text, const std::vector<std::string>& readings, bool loose) const;
  void EnsurePhraseIndex() const;

  std::unordered_map<std::string, std::vector<std::string>> charsExact_;
  std::unordered_map<std::string, std::vector<std::string>> charsToneless_;
  std::unordered_map<std::string, std::vector<std::string>> phrasesExact_;
  std::unordered_map<std::string, std::vector<std::string>> phrasesToneless_;
  std::unordered_map<std::string, uint32_t> freq_;
  std::unordered_map<std::string, uint32_t> charExactFreq_;
  std::unordered_map<std::string, uint32_t> charBaseFreq_;
  std::unordered_map<std::string, uint32_t> charFreq_;
  std::unordered_map<std::string, uint32_t> bigram_;
  std::unordered_map<std::string, std::string> heterophony_;
  mutable bool phraseIndexReady_ = false;
  mutable std::unordered_map<std::string, std::vector<std::pair<std::string, std::string>>> phrasesByHead_;
  mutable std::unordered_set<std::string> phraseTexts_;
  std::unordered_map<std::string, int> userFreq_;
  std::unordered_map<std::string, int> personalFreq_;
  ImeSettings settings_;
  UserHabits habits_;
  std::vector<CustomPhrase> custom_;
  unsigned long long userStamp_ = 0;
  bool personalFreqEnabled_ = true;
  bool personalDirty_ = false;
  double baseTotalFreq_ = 1;
  double totalFreq_ = 1;
  double totalChars_ = 1;
  double vocabSize_ = 1;
};

}  // namespace HsiaoHua
