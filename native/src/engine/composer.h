#pragma once

#include "bopomofo.h"
#include "dictionary.h"

#include <string>
#include <vector>

namespace HsiaoHua {

constexpr int kCandidatePageSize = 10;

struct KeyEvent {
  std::string key;
  bool shift = false;
  bool ctrl = false;
  bool alt = false;
  bool meta = false;
  bool literal = false;
};

struct ComposerState {
  std::string mode = "zh";
  bool composing = false;
  std::string preedit;
  std::string converted;
  std::string composition;
  std::vector<Candidate> candidates;
  int candidateIndex = 0;
  bool candidatesOpen = false;
  std::string commit;
  int caret = 0;
  int targetIndex = 0;
  int targetOffset = 0;
  std::string targetText;
  bool fullWidth = false;
};

class Composer {
 public:
  explicit Composer(Dictionary* dict);

  const ComposerState& HandleKey(const KeyEvent& event);
  const ComposerState& HandleKeyUp(const KeyEvent& event);
  const ComposerState& State() const { return state_; }
  const std::string& Mode() const { return mode_; }
  bool FullWidth() const { return fullWidth_; }
  bool Consumes(const KeyEvent& event) const;
  void ChooseCandidate(int index);
  void MoveCandidatePage(int delta);
  void ToggleMode();
  void ResetComposition();
  const ComposerState& InsertSymbol(const std::string& text);
  const ComposerState& InsertPaste(const std::string& text);

 private:
  struct Slot {
    SyllableBuilder builder;
    std::string text;
    bool locked = false;
    bool loose = false;
    bool literal = false;
    bool fromPhrase = false;
  };

  void Refresh();
  bool HandleCandidateKeys(const std::string& key);
  void InputSymbol(const std::string& symbol);
  void HandleSpace();
  void FinalizeCurrent(bool loose);
  void ConvertUnlocked();
  void ConvertRange(const std::string& precedingChar);
  double ContextScore(const std::string& prev, const std::string& text, int end, const std::vector<std::string>& readings,
                      bool loose) const;
  void OpenCandidates();
  void OpenAssociations();
  void ApplyAssociation(const Candidate& chosen);
  std::string AssociationSeedBeforeCaret() const;
  void LockSeedSlots(const std::string& seed);
  void ApplyDateTimeUnits();
  void ApplyParticleContext();
  void ApplyOrdinalDi();
  void PlaceReadingOnFirstPage();
  void OpenPunctuation();
  void MoveCandidate(int delta);
  void MoveCandidateOnPage(int delta);
  void MoveCursor(int delta);
  void MoveCursorTo(int position);
  void RestoreAllReadings();
  void Backspace(bool restoreReading);
  void DeleteForward();
  void InsertLiteral(const std::string& text);
  void InsertOrCommit(const std::string& text);
  int TargetIndex() const;
  void CommitComposition(bool convertPending);
  void CommitText(const std::string& text);
  std::string PrecedingChar(int index) const;
  bool IsComposing() const;
  void CloseCandidates();

  Dictionary* dict_;
  std::string mode_ = "zh";
  std::vector<Slot> slots_;
  SyllableBuilder current_;
  int cursor_ = 0;
  int caret_ = 0;
  std::vector<Candidate> candidates_;
  int candidateIndex_ = 0;
  bool candidatesOpen_ = false;
  bool punctuationOpen_ = false;
  bool associationOpen_ = false;
  std::string associationSeed_;
  std::string lastCommit_;
  std::string committedTail_;
  bool shiftArmed_ = false;
  bool shiftHeld_ = false;
  bool ctrlArmed_ = false;
  bool ctrlHeld_ = false;
  bool fullWidth_ = false;
  ComposerState state_;
};

}  // namespace HsiaoHua
