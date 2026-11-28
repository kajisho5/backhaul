// Matching a slot's Zoom name to the people in the meeting, forgiving of how a name is written
// (full/half width, capitals, spaces, hiragana/katakana, honorifics) but never guessing:
// when more than one person could be meant, nobody is picked.
#pragma once

#include <string>
#include <vector>

namespace backhaul {

// How closely two names agree. Smaller is closer.
enum class NameLevel {
  Exact = 1,  // the same text (leading/trailing blanks aside)
  Same = 2,   // the same after folding width, case, blanks, kana, honorifics, and separators
  Loose = 3,  // also: words in another order ("Taro Tanaka" / "Tanaka Taro"), or a note in
              // brackets on only one side ("Taro Tanaka (Room A)")
  None = 4,
};

// Names are UTF-8.
NameLevel compareNames(const std::string& wanted, const std::string& candidate);

struct NameAssignment {
  std::vector<int> candidateOf;  // per wanted name: index into the candidates, or -1
  std::vector<bool> ambiguous;   // per wanted name: left empty because several people (or several
                                 // slots) fit equally well
};

// Gives each wanted name the one candidate it is for. A pair is made only when it is the only
// fit at the closest level for both sides; exact matches are settled first. Empty wanted names
// and names with fewer than two characters are never matched above Exact.
NameAssignment assignNames(const std::vector<std::string>& wanted, const std::vector<std::string>& candidates);

}  // namespace backhaul
