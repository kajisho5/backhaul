#include "core/name_match.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace backhaul {
namespace {

using Text = std::u32string;

constexpr char32_t kRawByte = 0x110000;  // an invalid byte is kept as its own value, never equal to text

Text decode(const std::string& s) {
  Text out;
  std::size_t i = 0;
  while (i < s.size()) {
    const auto b = static_cast<unsigned char>(s[i]);
    std::size_t len = 0;
    char32_t cp = 0;
    char32_t min = 0;
    if (b < 0x80) {
      cp = b;
      len = 1;
    } else if ((b & 0xE0) == 0xC0) {
      cp = b & 0x1Fu;
      len = 2;
      min = 0x80;
    } else if ((b & 0xF0) == 0xE0) {
      cp = b & 0x0Fu;
      len = 3;
      min = 0x800;
    } else if ((b & 0xF8) == 0xF0) {
      cp = b & 0x07u;
      len = 4;
      min = 0x10000;
    }
    bool ok = len != 0 && i + len <= s.size();
    for (std::size_t k = 1; ok && k < len; ++k) {
      const auto c = static_cast<unsigned char>(s[i + k]);
      if ((c & 0xC0) != 0x80) ok = false;
      cp = (cp << 6) | (c & 0x3Fu);
    }
    if (ok && (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))) ok = false;
    if (!ok) {
      out.push_back(kRawByte + b);
      ++i;
    } else {
      out.push_back(cp);
      i += len;
    }
  }
  return out;
}

std::string encode(const Text& t) {
  std::string out;
  for (char32_t cp : t) {
    if (cp >= kRawByte) {
      out.push_back(static_cast<char>(cp - kRawByte));
    } else if (cp < 0x80) {
      out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
  }
  return out;
}

// Half-width katakana U+FF61..FF9D as full-width (index = code point - 0xFF61).
constexpr char32_t kHalfKana[] = {
    0x3002, 0x300C, 0x300D, 0x3001, 0x30FB, 0x30F2, 0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30E3, 0x30E5, 0x30E7,
    0x30C3, 0x30FC, 0x30A2, 0x30A4, 0x30A6, 0x30A8, 0x30AA, 0x30AB, 0x30AD, 0x30AF, 0x30B1, 0x30B3, 0x30B5, 0x30B7,
    0x30B9, 0x30BB, 0x30BD, 0x30BF, 0x30C1, 0x30C4, 0x30C6, 0x30C8, 0x30CA, 0x30CB, 0x30CC, 0x30CD, 0x30CE, 0x30CF,
    0x30D2, 0x30D5, 0x30D8, 0x30DB, 0x30DE, 0x30DF, 0x30E0, 0x30E1, 0x30E2, 0x30E4, 0x30E6, 0x30E8, 0x30E9, 0x30EA,
    0x30EB, 0x30EC, 0x30ED, 0x30EF, 0x30F3,
};

constexpr char32_t kDakuten = 0x3099;
constexpr char32_t kHandakuten = 0x309A;

// Width, case and half-width katakana. Hiragana stays hiragana for now: some honorifics are only
// recognised in hiragana.
char32_t foldChar(char32_t c) {
  if (c >= 0xFF01 && c <= 0xFF5E) c -= 0xFEE0;  // full-width ASCII
  if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
  if (c >= 0xFF61 && c <= 0xFF9D) return kHalfKana[c - 0xFF61];
  if (c == 0xFF9E || c == 0x309B) return kDakuten;
  if (c == 0xFF9F || c == 0x309C) return kHandakuten;
  return c;
}

bool isBlank(char32_t c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x3000 || c == 0xA0 || (c >= 0x2000 && c <= 0x200A) ||
         c == 0x202F || c == 0x205F || c == 0x200B || c == 0xFEFF;
}

// Characters that only separate words.
bool isSeparator(char32_t c) {
  return isBlank(c) || c == ',' || c == '_' || c == '-' || c == '.' || c == 0x30FB || c == 0x3001 || c == 0x3002 ||
         c == '/' || c == 0x2010 || c == 0x2212;
}

// Combines a base kana with a following voicing mark. Returns 0 when the pair does not combine.
char32_t voice(char32_t base, char32_t mark) {
  const bool hira = base >= 0x3041 && base <= 0x3096;
  const char32_t k = hira ? base + 0x60 : base;
  const bool hRow = k == 0x30CF || k == 0x30D2 || k == 0x30D5 || k == 0x30D8 || k == 0x30DB;
  char32_t out = 0;
  if (mark == kDakuten) {
    const bool plain = (k >= 0x30AB && k <= 0x30C1 && (k % 2) == 1) ||  // か..ち
                       (k >= 0x30C4 && k <= 0x30C8 && (k % 2) == 0) ||  // つ て と
                       hRow;
    if (plain) out = k + 1;
    if (k == 0x30A6) out = 0x30F4;  // ウ -> ヴ
  } else if (mark == kHandakuten && hRow) {
    out = k + 2;
  }
  if (out == 0) return 0;
  return hira ? out - 0x60 : out;
}

Text combineVoicing(const Text& in) {
  Text out;
  for (char32_t c : in) {
    if ((c == kDakuten || c == kHandakuten) && !out.empty()) {
      const char32_t v = voice(out.back(), c);
      if (v != 0) {
        out.back() = v;
        continue;
      }
    }
    out.push_back(c);
  }
  return out;
}

char32_t toKatakana(char32_t c) {
  if (c >= 0x3041 && c <= 0x3096) return c + 0x60;
  if (c == 0x309D || c == 0x309E) return c + 0x60;
  return c;
}

bool isOpener(char32_t c) {
  return c == '(' || c == '[' || c == '{' || c == '<' || c == 0x3010 || c == 0x300C || c == 0x300E || c == 0x3014 ||
         c == 0x3008 || c == 0x300A;
}
bool isCloser(char32_t c) {
  return c == ')' || c == ']' || c == '}' || c == '>' || c == 0x3011 || c == 0x300D || c == 0x300F || c == 0x3015 ||
         c == 0x3009 || c == 0x300B;
}

Text lit(const char32_t* s) { return Text(s); }

bool endsWith(const Text& t, const Text& suffix) {
  return t.size() >= suffix.size() && std::equal(suffix.begin(), suffix.end(), t.end() - static_cast<std::ptrdiff_t>(suffix.size()));
}

// Honorifics written in hiragana or kanji. Katakana (サン) is left alone on purpose: it is
// usually a foreign name.
const std::vector<Text>& suffixHonorifics() {
  // (さん さま せんせい くん ちゃん どの 様 先生 氏 殿 君 博士 教授 はかせ)
  static const std::vector<Text> list = {lit(U"\u3055\u3093"),   lit(U"\u3055\u307E"), lit(U"\u305B\u3093\u305B\u3044"), lit(U"\u304F\u3093"), lit(U"\u3061\u3083\u3093"),
                                         lit(U"\u3069\u306E"),   lit(U"\u69D8"),   lit(U"\u5148\u751F"),     lit(U"\u6C0F"),   lit(U"\u6BBF"),
                                         lit(U"\u541B"),     lit(U"\u535A\u58EB"), lit(U"\u6559\u6388"),     lit(U"\u306F\u304B\u305B")};
  return list;
}

bool isTitleWord(const Text& t) {
  static const std::vector<Text> words = {lit(U"dr"), lit(U"mr"), lit(U"mrs"), lit(U"ms"), lit(U"miss"), lit(U"prof")};
  return std::find(words.begin(), words.end(), t) != words.end();
}

struct Parts {
  std::vector<Text> words;  // the name, word by word, in katakana, without honorifics
  Text note;                // what was in brackets, words joined
  std::string key;          // words joined (level Same)
  std::string trimmed;      // the text itself, outer ASCII blanks removed (level Exact)
};

std::vector<Text> splitWords(const Text& in) {
  std::vector<Text> words;
  Text cur;
  for (char32_t c : in) {
    if (isSeparator(c)) {
      if (!cur.empty()) words.push_back(std::move(cur));
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) words.push_back(std::move(cur));
  return words;
}

void stripHonorifics(std::vector<Text>* words) {
  if (words->size() > 1 && isTitleWord(words->front())) words->erase(words->begin());
  if (words->empty()) return;
  Text& last = words->back();
  for (const Text& h : suffixHonorifics()) {
    if (!endsWith(last, h)) continue;
    if (last.size() > h.size()) {
      last.resize(last.size() - h.size());
    } else if (words->size() > 1) {
      words->pop_back();  // a word that is only an honorific ("田中 様")
    }
    break;
  }
}

Parts parse(const std::string& raw) {
  Parts p;
  std::size_t b = 0, e = raw.size();
  const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
  while (b < e && blank(raw[b])) ++b;
  while (e > b && blank(raw[e - 1])) --e;
  p.trimmed = raw.substr(b, e - b);

  Text folded;
  for (char32_t c : decode(raw)) folded.push_back(foldChar(c));
  folded = combineVoicing(folded);

  // Split what is in brackets from the name itself. An opener without a closer is a separator.
  Text main, note;
  for (std::size_t i = 0; i < folded.size(); ++i) {
    if (isOpener(folded[i])) {
      std::size_t j = i + 1;
      while (j < folded.size() && !isCloser(folded[j])) ++j;
      if (j < folded.size()) {
        note.push_back(' ');
        note.append(folded, i + 1, j - i - 1);
        main.push_back(' ');
        i = j;
        continue;
      }
      main.push_back(' ');
      continue;
    }
    if (isCloser(folded[i])) {
      main.push_back(' ');
      continue;
    }
    main.push_back(folded[i]);
  }

  p.words = splitWords(main);
  stripHonorifics(&p.words);
  for (Text& w : p.words) {
    for (char32_t& c : w) c = toKatakana(c);
  }
  Text noteWords;
  for (Text w : splitWords(note)) {
    for (char32_t& c : w) c = toKatakana(c);
    noteWords += w;
    noteWords.push_back(' ');
  }
  p.note = noteWords;
  Text joined;
  for (const Text& w : p.words) joined += w;
  p.key = encode(joined);
  return p;
}

// Number of characters in the folded name (words only).
std::size_t length(const Parts& p) {
  std::size_t n = 0;
  for (const Text& w : p.words) n += w.size();
  return n;
}

NameLevel compareParts(const Parts& a, const Parts& b) {
  if (a.trimmed.empty() || b.trimmed.empty()) return NameLevel::None;
  if (a.trimmed == b.trimmed) return NameLevel::Exact;
  // Too short to say anything about (one character, or nothing left once honorifics are gone).
  if (length(a) < 2 || length(b) < 2) return NameLevel::None;
  if (a.key == b.key && a.note == b.note) return NameLevel::Same;
  std::vector<Text> wa = a.words, wb = b.words;
  std::sort(wa.begin(), wa.end());
  std::sort(wb.begin(), wb.end());
  if (wa == wb && (a.note == b.note || a.note.empty() || b.note.empty())) return NameLevel::Loose;
  return NameLevel::None;
}

}  // namespace

NameLevel compareNames(const std::string& wanted, const std::string& candidate) {
  return compareParts(parse(wanted), parse(candidate));
}

NameAssignment assignNames(const std::vector<std::string>& wanted, const std::vector<std::string>& candidates) {
  const std::size_t ns = wanted.size(), nc = candidates.size();
  NameAssignment result;
  result.candidateOf.assign(ns, -1);
  result.ambiguous.assign(ns, false);

  std::vector<Parts> w, c;
  for (const std::string& s : wanted) w.push_back(parse(s));
  for (const std::string& s : candidates) c.push_back(parse(s));
  std::vector<NameLevel> level(ns * nc, NameLevel::None);
  for (std::size_t i = 0; i < ns; ++i) {
    for (std::size_t k = 0; k < nc; ++k) level[i * nc + k] = compareParts(w[i], c[k]);
  }

  std::vector<bool> taken(nc, false);
  for (const NameLevel upTo : {NameLevel::Exact, NameLevel::Same, NameLevel::Loose}) {
    std::vector<std::pair<std::size_t, std::size_t>> pairs;
    for (std::size_t i = 0; i < ns; ++i) {
      if (result.candidateOf[i] >= 0) continue;
      std::size_t fits = 0, only = 0;
      for (std::size_t k = 0; k < nc; ++k) {
        if (taken[k] || level[i * nc + k] > upTo) continue;
        ++fits;
        only = k;
      }
      if (fits != 1) continue;
      // The person must fit no other open slot at this level either.
      std::size_t slots = 0;
      for (std::size_t j = 0; j < ns; ++j) {
        if (result.candidateOf[j] < 0 && level[j * nc + only] <= upTo) ++slots;
      }
      if (slots == 1) pairs.emplace_back(i, only);
    }
    for (const auto& [i, k] : pairs) {
      result.candidateOf[i] = static_cast<int>(k);
      taken[k] = true;
    }
  }

  for (std::size_t i = 0; i < ns; ++i) {
    if (result.candidateOf[i] >= 0) continue;
    for (std::size_t k = 0; k < nc; ++k) {
      if (!taken[k] && level[i * nc + k] != NameLevel::None) result.ambiguous[i] = true;
    }
  }
  return result;
}

}  // namespace backhaul
