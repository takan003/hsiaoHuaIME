#pragma once

#include "bopomofo.h"
#include "dictionary.h"

#include <string>
#include <vector>

namespace wanyung {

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
};

class Composer {
 public:
  explicit Composer(Dictionary* dict);

  const ComposerState& HandleKey(const KeyEvent& event);
  const ComposerState& HandleKeyUp(const KeyEvent& event);
  const ComposerState& State() const { return state_; }
  const std::string& Mode() const { return mode_; }
  bool Consumes(const KeyEvent& event) const;
  void ChooseCandidate(int index);
  void ToggleMode();
  void ResetComposition();

 private:
  struct Slot {
    SyllableBuilder builder;
    std::string text;
    bool locked = false;
    bool loose = false;
    bool literal = false;
  };

  void Refresh();
  bool HandleCandidateKeys(const std::string& key);
  void InputSymbol(const std::string& symbol);
  void HandleSpace();
  void FinalizeCurrent(bool loose);
  void ConvertUnlocked();
  void ConvertRange();
  void OpenCandidates();
  void OpenPunctuation();
  void MoveCandidate(int delta);
  void MoveCursor(int delta);
  void Backspace();
  void InsertLiteral(const std::string& text);
  void InsertOrCommit(const std::string& text);
  int TargetIndex() const;
  void CommitComposition(bool convertPending);
  void CommitText(const std::string& text);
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
  std::string lastCommit_;
  bool shiftArmed_ = false;
  bool shiftHeld_ = false;
  ComposerState state_;
};

}  // namespace wanyung
