// The menu bar of the operator screen: which entries exist, their keys, and when each can
// be pressed. Plain C++ so that the rules are tested on every system; the screen only
// shows what this says.
#pragma once

#include <string_view>
#include <vector>

namespace backhaul {

// What decides whether an entry can be pressed.
struct MenuContext {
  bool locked = false;        // the show lock is on
  bool inMeeting = false;     // this PC is in a meeting (or on its way in / back)
  bool canPickFiles = false;  // the system's file windows are available
  bool hasLog = false;        // the show log has at least one line
};

struct MenuEntry {
  std::string_view id;        // "file.open", "settings.audio", ...
  std::string_view shortcut;  // Qt's portable text ("Ctrl+O"); empty: no key of our own
  std::string_view native;    // shown beside the entry but handled by the system ("Alt+F4")
};

// Every entry of the menu bar and of the strip under it, in the order they are shown.
const std::vector<MenuEntry>& menuEntries();

// False for an id that is not in menuEntries().
bool menuEnabled(std::string_view id, const MenuContext& context);

// The settings pages the "settings.<page>" entries lead to (same keys as SettingsScreen).
const std::vector<std::string_view>& settingsPageKeys();

}  // namespace backhaul
