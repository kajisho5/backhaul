#include "core/menu_rules.h"

namespace backhaul {

namespace {

// While the show lock is on, everything that prepares or changes something is shut. What
// only reads (the show log, the diagnostics file) and closing the window stay open.
bool always(const MenuContext&) { return true; }
bool unlocked(const MenuContext& c) { return !c.locked; }

struct Rule {
  MenuEntry entry;
  bool (*enabled)(const MenuContext&);
};

bool openProject(const MenuContext& c) { return !c.locked && c.canPickFiles && !c.inMeeting; }
bool saveProject(const MenuContext& c) { return !c.locked && c.canPickFiles; }
// A new project from a template replaces the role and the slots, like opening one; it needs no file window.
bool newFromTemplate(const MenuContext& c) { return !c.locked && !c.inMeeting; }
bool saveLog(const MenuContext& c) { return c.canPickFiles && c.hasLog; }
bool saveReport(const MenuContext& c) { return c.canPickFiles && c.hasLog; }  // the report is made from the log
bool saveDiagnostics(const MenuContext& c) { return c.canPickFiles; }
// The role decides how this PC joins, so it is fixed during a meeting.
bool changeRole(const MenuContext& c) { return !c.locked && !c.inMeeting; }

const std::vector<Rule>& rules() {
  static const std::vector<Rule> all = {
      {{"file.newlecture", "", ""}, newFromTemplate},
      {{"file.newcongress", "", ""}, newFromTemplate},
      {{"file.newstream", "", ""}, newFromTemplate},
      {{"file.open", "Ctrl+O", ""}, openProject},
      {{"file.save", "Ctrl+S", ""}, saveProject},
      {{"file.log", "", ""}, saveLog},
      {{"file.report", "", ""}, saveReport},
      {{"file.diagnostics", "", ""}, saveDiagnostics},
      {{"file.quit", "", "Alt+F4"}, always},
      {{"settings.role", "Ctrl+R", ""}, changeRole},
      {{"settings.check", "F5", ""}, unlocked},
      {{"settings.zoom", "", ""}, unlocked},
      {{"settings.slots", "", ""}, unlocked},
      {{"settings.video", "", ""}, unlocked},
      {{"settings.audio", "", ""}, unlocked},
      {{"settings.return", "", ""}, unlocked},
      {{"settings.project", "", ""}, unlocked},
      {{"settings.osc", "", ""}, unlocked},
      {{"settings.look", "", ""}, unlocked},
      {{"settings.software", "", ""}, unlocked},
      {{"language.en", "", ""}, unlocked},
      {{"language.ja", "", ""}, unlocked},
      {{"help.update", "", ""}, unlocked},
      {{"help.licence", "", ""}, unlocked},
      {{"help.about", "", ""}, unlocked},
      {{"strip.grid", "", ""}, unlocked},
      {{"strip.colorbars", "Ctrl+B", ""}, unlocked},
      // The number over the outputs is refused during the lock (AppState::flashTags).
      {{"strip.numbers", "F2", ""}, unlocked},
  };
  return all;
}

}  // namespace

const std::vector<MenuEntry>& menuEntries() {
  static const std::vector<MenuEntry> list = [] {
    std::vector<MenuEntry> out;
    for (const Rule& r : rules()) out.push_back(r.entry);
    return out;
  }();
  return list;
}

bool menuEnabled(std::string_view id, const MenuContext& context) {
  for (const Rule& r : rules()) {
    if (r.entry.id == id) return r.enabled(context);
  }
  return false;
}

const std::vector<std::string_view>& settingsPageKeys() {
  static const std::vector<std::string_view> keys = {"check", "zoom",   "slots", "video",   "audio",
                                                     "return", "project", "osc",   "look", "software"};
  return keys;
}

}  // namespace backhaul
