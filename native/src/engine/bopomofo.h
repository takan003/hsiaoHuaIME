#pragma once

#include <string>

namespace HsiaoHua {

bool IsBopomofo(const std::string& symbol);

class SyllableBuilder {
 public:
  std::string initial;
  std::string medial;
  std::string final;
  std::string tone;

  bool Empty() const;
  std::string Reading() const;
  bool Complete() const;
  SyllableBuilder Clone() const;
  bool CanAccept(const std::string& symbol) const;
  bool Accept(const std::string& symbol);
  bool Backspace();
  void Clear();
};

}  // namespace HsiaoHua
