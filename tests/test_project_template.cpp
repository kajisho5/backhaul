#include <set>
#include <string>

#include "check.h"
#include "core/menu_rules.h"
#include "core/project_template.h"

using namespace backhaul;

void testProjectTemplate() {
  const auto& all = projectTemplates();
  // The three starting points, in the order of the menu.
  CHECK(all.size() == 3);
  CHECK(all.size() == 3 && all[0].id == "lecture" && all[1].id == "congress" && all[2].id == "stream");

  std::set<std::string> ids;
  for (const ProjectTemplate& t : all) {
    CHECK(!t.id.empty() && ids.insert(std::string(t.id)).second);
    CHECK(findProjectTemplate(t.id) == &t);

    // Only the roles that a project can hold, and none that asks the operator again.
    CHECK(t.role != Role::Unset);
    int people = 0, shares = 0;
    bool shareSeen = false;
    for (const TemplateSlot& s : t.entries) {
      if (s.share) {
        ++shares;
        shareSeen = true;
        CHECK(s.label == TemplateLabel::Slide);
      } else {
        ++people;
        CHECK(!shareSeen);  // people first, then the shared screens
        CHECK(s.label == TemplateLabel::Presenter);
      }
    }
    CHECK(people >= 1 && people <= 16);  // the most a project holds
    CHECK(shares <= 4);
    if (t.role == Role::TwoShot) CHECK(people >= 2);  // the project is refused with fewer
    if (t.grid) CHECK(!singleOutput(t.role));          // 2 x 2 is for a PC that shows all slots

    // Every template has its entry in the menu, and that entry is shut during the show.
    const std::string entry = "file.new" + std::string(t.id);
    bool inMenu = false;
    for (const MenuEntry& e : menuEntries()) inMenu = inMenu || e.id == entry;
    CHECK(inMenu);
  }
  // ...and every "file.new..." entry of the menu is a template.
  for (const MenuEntry& e : menuEntries()) {
    if (e.id.rfind("file.new", 0) == 0) CHECK(findProjectTemplate(e.id.substr(8)) != nullptr);
  }

  // The three differ in what the description says: few people one by one, many together in 2 x 2, two side by side.
  CHECK(!all[0].grid && all[0].role == Role::All && all[0].entries.size() <= 5);
  CHECK(all[1].grid && all[1].role == Role::All && all[1].entries.size() > all[0].entries.size());
  CHECK(all[2].role == Role::TwoShot && all[2].entries.size() == 3 && all[2].entries[2].share);

  CHECK(findProjectTemplate("") == nullptr && findProjectTemplate("nothing") == nullptr);
}
