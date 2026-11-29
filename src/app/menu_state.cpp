#include "menu_state.h"

#include "app_state.h"

MenuState::MenuState(AppState& app, Sources sources, QObject* parent)
    : QObject(parent), app_(app), sources_(std::move(sources)) {
  for (const backhaul::MenuEntry& e : backhaul::menuEntries()) {
    const QString id = QString::fromUtf8(e.id.data(), static_cast<qsizetype>(e.id.size()));
    if (!e.shortcut.empty()) keys_.insert(id, QString::fromUtf8(e.shortcut.data(), static_cast<qsizetype>(e.shortcut.size())));
    const std::string_view text = !e.shortcut.empty() ? e.shortcut : e.native;
    if (!text.empty()) shown_.insert(id, QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())));
  }
  connect(&app_, &AppState::changed, this, &MenuState::refresh);
  refresh();
}

backhaul::MenuContext MenuState::context() const {
  backhaul::MenuContext c;
  c.locked = app_.locked();
  c.inMeeting = sources_.inMeeting && sources_.inMeeting();
  c.canPickFiles = sources_.canPickFiles && sources_.canPickFiles();
  c.hasLog = sources_.logCount && sources_.logCount() > 0;
  return c;
}

void MenuState::refresh() {
  const backhaul::MenuContext c = context();
  QVariantMap now;
  for (const backhaul::MenuEntry& e : backhaul::menuEntries()) {
    now.insert(QString::fromUtf8(e.id.data(), static_cast<qsizetype>(e.id.size())), backhaul::menuEnabled(e.id, c));
  }
  if (now == enabled_) return;
  enabled_ = now;
  emit changed();
}
