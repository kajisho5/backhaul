#include <string>
#include <vector>

#include "check.h"
#include "core/name_match.h"

using namespace backhaul;

namespace {
bool same(const char* a, const char* b) { return compareNames(a, b) <= NameLevel::Same; }
bool loose(const char* a, const char* b) { return compareNames(a, b) <= NameLevel::Loose; }
bool never(const char* a, const char* b) { return compareNames(a, b) == NameLevel::None; }
}  // namespace

void testNameMatch() {
  CHECK(compareNames("田中 太郎", "田中 太郎") == NameLevel::Exact);
  CHECK(compareNames("  田中 太郎 ", "田中 太郎") == NameLevel::Exact);

  // width, case
  CHECK(same("Ｏｔｔｅｒ Ｋａｗａ", "otter kawa"));
  CHECK(same("OTTER KAWA", "Otter Kawa"));
  CHECK(same("ＡＢＣ１２３", "abc123"));
  // blanks (half, full, none, tab)
  CHECK(same("田中太郎", "田中 太郎"));
  CHECK(same("田中　太郎", "田中太郎"));
  CHECK(same("Otter  Kawa", "OtterKawa"));
  CHECK(same("田中 太郎", "田中太郎"));
  // separators
  CHECK(same("Otter_Kawa", "Otter Kawa"));
  CHECK(same("ジョン・スミス", "ジョン スミス"));
  CHECK(same("ジョン･スミス", "ジョンスミス"));
  // hiragana / katakana, half-width katakana, decomposed voicing
  CHECK(same("たなか たろう", "タナカ タロウ"));
  CHECK(same("ﾀﾅｶ ﾀﾛｳ", "タナカ タロウ"));
  CHECK(same("ﾊﾞﾝ ﾊﾟﾝ", "バン パン"));
  CHECK(same("ばん", "バン"));
  CHECK(same("バン", "バン"));            // decomposed
  CHECK(same("ばん", "ばん"));
  CHECK(same("ヴァイオリン", "ヴァイオリン"));
  CHECK(never("バン", "パン"));
  CHECK(never("カン", "ガン"));
  // honorifics
  CHECK(same("田中太郎さん", "田中太郎"));
  CHECK(same("田中 太郎 様", "田中太郎"));
  CHECK(same("田中太郎先生", "田中 太郎"));
  CHECK(same("田中くん", "田中"));
  CHECK(same("たなかちゃん", "タナカ"));
  CHECK(same("Dr. Otter Kawa", "Otter Kawa"));
  CHECK(same("Mr Otter Kawa", "otter kawa"));
  CHECK(same("田中太郎氏", "田中太郎"));
  // katakana サン is a name, not an honorific
  CHECK(never("ジェームス サン", "ジェームス"));
  // a lone honorific is not a name
  CHECK(never("さん", "様"));
  // brackets
  CHECK(same("田中太郎（A社）", "田中太郎(A社)"));
  CHECK(same("田中太郎【A社】", "田中太郎 (a社)"));
  CHECK(loose("田中太郎", "田中太郎（会場）"));
  CHECK(never("田中太郎（A社）", "田中太郎（B社）"));
  // word order
  CHECK(compareNames("Taro Tanaka", "Tanaka Taro") == NameLevel::Loose);
  CHECK(compareNames("太郎 田中", "田中 太郎") == NameLevel::Loose);
  CHECK(never("太郎田中", "田中太郎"));  // no spaces, nothing to reorder

  // other people
  CHECK(never("田中太郎", "田中次郎"));
  CHECK(never("田中太郎", "田中"));
  CHECK(never("Otter Kawa", "Otter Kawasaki"));
  CHECK(never("田中太郎", "山田太郎"));
  // too short to say anything beyond an exact copy
  CHECK(never("A", "ａ"));
  CHECK(compareNames("A", "A") == NameLevel::Exact);
  CHECK(never("", ""));
  CHECK(never("田中", ""));
  CHECK(never("様", "さん"));
  // invalid UTF-8 never equals other text
  CHECK(never("\xFF\xFE", "\xFE\xFF"));
  CHECK(compareNames("\xFF\xFE", "\xFF\xFE") == NameLevel::Exact);

  {  // each slot gets its person
    const NameAssignment a = assignNames({"田中 太郎", "Otter Kawa", "鈴木花子"}, {"Kawa Otter", "鈴木 花子 さん", "田中太郎"});
    CHECK(a.candidateOf[0] == 2);
    CHECK(a.candidateOf[1] == 0);
    CHECK(a.candidateOf[2] == 1);
    CHECK(!a.ambiguous[0] && !a.ambiguous[1] && !a.ambiguous[2]);
  }
  {  // two people fit one slot: nobody is picked
    const NameAssignment a = assignNames({"田中太郎"}, {"田中 太郎", "田中　太郎"});
    CHECK(a.candidateOf[0] == -1);
    CHECK(a.ambiguous[0]);
  }
  {  // an exact copy wins over a looser one
    const NameAssignment a = assignNames({"田中太郎"}, {"田中 太郎", "田中太郎"});
    CHECK(a.candidateOf[0] == 1);
  }
  {  // two exact copies are still two people
    const NameAssignment a = assignNames({"田中太郎"}, {"田中太郎", "田中太郎"});
    CHECK(a.candidateOf[0] == -1 && a.ambiguous[0]);
  }
  {  // two slots fit one person: nobody is picked for either
    const NameAssignment a = assignNames({"田中太郎", "田中 太郎"}, {"田中太郎さん"});
    CHECK(a.candidateOf[0] == -1 && a.candidateOf[1] == -1);
    CHECK(a.ambiguous[0] && a.ambiguous[1]);
  }
  {  // the exact slot keeps its person, the other slot does not borrow it
    const NameAssignment a = assignNames({"田中太郎", "田中 太郎"}, {"田中太郎"});
    CHECK(a.candidateOf[0] == 0);
    CHECK(a.candidateOf[1] == -1);
  }
  {  // same name with different notes in brackets is not settled by guessing
    const NameAssignment a = assignNames({"田中太郎"}, {"田中太郎（A社）", "田中太郎（B社）"});
    CHECK(a.candidateOf[0] == -1 && a.ambiguous[0]);
    const NameAssignment b = assignNames({"田中太郎（A社）"}, {"田中太郎（A社）", "田中太郎（B社）"});
    CHECK(b.candidateOf[0] == 0);
  }
  {  // nobody matches
    const NameAssignment a = assignNames({"田中太郎", ""}, {"山田花子"});
    CHECK(a.candidateOf[0] == -1 && !a.ambiguous[0]);
    CHECK(a.candidateOf[1] == -1 && !a.ambiguous[1]);
  }
  {  // empty inputs
    CHECK(assignNames({}, {"x"}).candidateOf.empty());
    CHECK(assignNames({"田中太郎"}, {}).candidateOf[0] == -1);
  }
}
