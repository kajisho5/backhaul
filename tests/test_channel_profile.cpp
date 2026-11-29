#include <string>

#include "check.h"
#include "core/channel_profile.h"

using namespace backhaul;

void testChannelProfile() {
  CHECK(cleanChannelName("FOH L") == "FOH L");
  CHECK(cleanChannelName("  FOH \t  L  ") == "FOH L");
  CHECK(cleanChannelName("\xE3\x80\x80" "\xE3\x83\xA1\xE3\x82\xA4\xE3\x83\xB3" "\xE3\x80\x80") == "\xE3\x83\xA1\xE3\x82\xA4\xE3\x83\xB3");  // full-width spaces around "メイン"
  CHECK(cleanChannelName("a\nb") == "a b");
  CHECK(cleanChannelName("   ").empty() && cleanChannelName("").empty());
  CHECK(cleanChannelName("\xFF\xFE").empty());               // not UTF-8
  CHECK(cleanChannelName("ab\xE3\x83").empty());             // cut in the middle of a character
  {  // cut by characters, never in the middle of one
    std::string kana;
    for (int i = 0; i < 40; ++i) kana += "\xE3\x81\x82";  // "あ"
    const std::string cut = cleanChannelName(kana);
    CHECK(cut.size() == kMaxChannelNameChars * 3);
    CHECK(cleanChannelName(std::string(40, 'x')) == std::string(kMaxChannelNameChars, 'x'));
    // a space that would be last is not kept
    CHECK(cleanChannelName(std::string(kMaxChannelNameChars - 1, 'x') + " yy") == std::string(kMaxChannelNameChars - 1, 'x'));
  }
  CHECK(channelLabel(3, "") == "ch 3");
  CHECK(channelLabel(3, "FOH L") == "ch 3 FOH L");

  ChannelProfileBook book;
  CHECK(!book.store("", {}) && book.size() == 0);
  CHECK(book.find("Sample Dante Card") == nullptr);
  ChannelProfile p;
  p.names = {"FOH L", "FOH R"};
  p.routes = {1u, 2u, 0u};
  CHECK(book.store("Sample Dante Card", p));
  const ChannelProfile* found = book.find("Sample Dante Card");
  CHECK(found != nullptr && found->names.size() == 2 && found->names[1] == "FOH R" && found->routes[1] == 2u);
  p.names = {"Mon 1"};
  CHECK(book.store("Sample Dante Card", p) && book.size() == 1);  // replaced, not added
  CHECK(book.find("Sample Dante Card")->names.size() == 1);
  for (std::size_t i = 0; i < kMaxChannelProfiles + 3; ++i) book.store("dev" + std::to_string(i), p);
  CHECK(book.size() == kMaxChannelProfiles);
  CHECK(book.find("Sample Dante Card") == nullptr);  // the oldest went first
  CHECK(book.find("dev" + std::to_string(kMaxChannelProfiles + 2)) != nullptr);
}
