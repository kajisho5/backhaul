#include <set>
#include <string>

#include "check.h"
#include "core/menu_rules.h"

using namespace backhaul;

void testMenuRules() {
  MenuContext ready;
  ready.canPickFiles = true;
  ready.hasLog = true;
  MenuContext locked = ready;
  locked.locked = true;
  MenuContext meeting = ready;
  meeting.inMeeting = true;
  MenuContext noWindows;  // a system without the file windows

  // Before the show everything can be pressed.
  for (const MenuEntry& e : menuEntries()) CHECK(menuEnabled(e.id, ready));

  // Under the show lock only these stay pressable: they change nothing about the set-up.
  const std::set<std::string> openWhenLocked = {"file.log", "file.report", "file.diagnostics", "file.quit"};
  for (const MenuEntry& e : menuEntries()) {
    CHECK(menuEnabled(e.id, locked) == (openWhenLocked.count(std::string(e.id)) > 0));
  }
  // Project: open and save are shut by the lock, the log is not.
  CHECK(!menuEnabled("file.open", locked) && !menuEnabled("file.save", locked));
  CHECK(menuEnabled("file.log", locked) && menuEnabled("file.report", locked));
  // Every settings page, the role, the language and the help entries that lead to a page are shut.
  for (std::string_view key : settingsPageKeys()) CHECK(!menuEnabled(std::string("settings.") + std::string(key), locked));
  CHECK(!menuEnabled("settings.role", locked) && !menuEnabled("language.en", locked) && !menuEnabled("language.ja", locked));
  CHECK(!menuEnabled("help.update", locked) && !menuEnabled("help.licence", locked) && !menuEnabled("help.about", locked));
  CHECK(!menuEnabled("strip.grid", locked) && !menuEnabled("strip.colorbars", locked) && !menuEnabled("strip.numbers", locked));

  // In a meeting: opening a project and changing the role are refused (they replace the
  // role and the devices); saving is allowed.
  CHECK(!menuEnabled("file.open", meeting) && menuEnabled("file.save", meeting) && !menuEnabled("settings.role", meeting));
  CHECK(menuEnabled("settings.audio", meeting) && menuEnabled("help.update", meeting));

  // A new project from a template: shut by the lock and by a meeting (it replaces the role), not by a missing file window.
  for (const char* id : {"file.newlecture", "file.newcongress", "file.newstream"}) {
    CHECK(menuEnabled(id, ready) && !menuEnabled(id, locked) && !menuEnabled(id, meeting) && menuEnabled(id, noWindows));
  }

  // No file windows: nothing that needs one. An empty log has nothing to save.
  CHECK(!menuEnabled("file.open", noWindows) && !menuEnabled("file.save", noWindows));
  CHECK(!menuEnabled("file.log", noWindows) && !menuEnabled("file.report", noWindows) && !menuEnabled("file.diagnostics", noWindows));
  MenuContext emptyLog = ready;
  emptyLog.hasLog = false;
  CHECK(!menuEnabled("file.log", emptyLog) && !menuEnabled("file.report", emptyLog) && menuEnabled("file.diagnostics", emptyLog));

  // An id that is not in the table is never pressable.
  CHECK(!menuEnabled("file.nothing", ready) && !menuEnabled("", ready));

  // Ids are unique, and so are the keys; F2 (the number over the outputs) is kept as it was.
  std::set<std::string> ids, keys;
  for (const MenuEntry& e : menuEntries()) {
    CHECK(ids.insert(std::string(e.id)).second);
    if (!e.shortcut.empty()) CHECK(keys.insert(std::string(e.shortcut)).second);
    if (!e.native.empty()) CHECK(e.shortcut.empty());  // the system handles it: no second handler
  }
  const std::set<std::string> expected = {"Ctrl+O", "Ctrl+S", "Ctrl+R", "F5", "Ctrl+B", "F2"};
  CHECK(keys == expected);
  for (const MenuEntry& e : menuEntries()) {
    if (e.id == "strip.numbers") CHECK(e.shortcut == "F2");
  }

  // Every settings page has its entry, and the other way round.
  CHECK(settingsPageKeys().size() == 10);
  for (std::string_view key : settingsPageKeys()) CHECK(ids.count("settings." + std::string(key)) == 1);
  size_t pages = 0;
  for (const std::string& id : ids) pages += id.rfind("settings.", 0) == 0 && id != "settings.role";
  CHECK(pages == settingsPageKeys().size());
}
