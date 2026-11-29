// What the menu bar of the operator screen may do right now. The rules are in
// core/menu_rules.h (tested without Qt); this hands them to the screen and says when they
// change.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <functional>

#include "core/menu_rules.h"

class AppState;

class MenuState final : public QObject {
  Q_OBJECT
  // id -> whether the entry can be pressed now. One property, so that a screen binding
  // that reads it is asked again whenever any entry changes.
  Q_PROPERTY(QVariantMap enabled READ enabled NOTIFY changed)
  // id -> the key we handle ourselves ("Ctrl+O"); and id -> the text shown beside the entry
  // (also the system's keys such as "Alt+F4").
  Q_PROPERTY(QVariantMap keys READ keys CONSTANT)
  Q_PROPERTY(QVariantMap shown READ shown CONSTANT)

 public:
  struct Sources {
    std::function<bool()> inMeeting;
    std::function<int()> logCount;
    std::function<bool()> canPickFiles;
  };
  MenuState(AppState& app, Sources sources, QObject* parent = nullptr);

  QVariantMap enabled() const { return enabled_; }
  QVariantMap keys() const { return keys_; }
  QVariantMap shown() const { return shown_; }
  backhaul::MenuContext context() const;
  // Looks at the situation again; says `changed` only when an entry is now different.
  void refresh();

 signals:
  void changed();

 private:
  AppState& app_;
  Sources sources_;
  QVariantMap enabled_, keys_, shown_;
};
