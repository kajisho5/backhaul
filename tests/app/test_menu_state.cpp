// The menu bar's switches follow the show lock, the meeting and the log; and the screen
// asks for exactly the entries the rules know.
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSet>
#include <QDir>

#include "app_state.h"
#include "check.h"
#include "menu_state.h"

namespace {

bool on(const MenuState& m, const char* id) { return m.enabled().value(QString::fromLatin1(id)).toBool(); }

}  // namespace

int main(int argc, char* argv[]) {
  QGuiApplication qtApp(argc, argv);

  AppState app;
  bool inMeeting = false, windows = true;
  int logLines = 0;
  MenuState menu(app, {[&] { return inMeeting; }, [&] { return logLines; }, [&] { return windows; }});
  int changes = 0;
  QObject::connect(&menu, &MenuState::changed, &menu, [&changes] { ++changes; });

  // Ready for the show: the project can be opened and saved, an empty log cannot be saved.
  CHECK(on(menu, "file.open") && on(menu, "file.save") && on(menu, "file.diagnostics") && on(menu, "file.quit"));
  CHECK(!on(menu, "file.log") && !on(menu, "file.report"));
  CHECK(on(menu, "settings.audio") && on(menu, "settings.role") && on(menu, "help.about") && on(menu, "strip.colorbars"));

  // The log gets a line: it can be saved. The screen is told once.
  logLines = 3;
  menu.refresh();
  CHECK(on(menu, "file.log") && on(menu, "file.report") && changes == 1);
  menu.refresh();  // nothing is different: nothing is said
  CHECK(changes == 1);

  // A meeting: opening a project and changing the role are shut, saving is not.
  inMeeting = true;
  menu.refresh();
  CHECK(!on(menu, "file.open") && !on(menu, "settings.role") && on(menu, "file.save") && on(menu, "settings.video"));
  inMeeting = false;
  menu.refresh();

  // The show lock (AppState tells; nobody has to call refresh): only reading entries and quit stay.
  changes = 0;
  app.setLocked(true);
  CHECK(changes >= 1);
  CHECK(!on(menu, "file.open") && !on(menu, "file.save") && !on(menu, "settings.role") && !on(menu, "settings.check"));
  CHECK(!on(menu, "language.en") && !on(menu, "help.update") && !on(menu, "strip.grid") && !on(menu, "strip.colorbars") && !on(menu, "strip.numbers"));
  CHECK(on(menu, "file.log") && on(menu, "file.report") && on(menu, "file.diagnostics") && on(menu, "file.quit"));
  app.setLocked(false);
  CHECK(on(menu, "file.open") && on(menu, "settings.check") && on(menu, "strip.numbers"));

  // A system without the file windows.
  windows = false;
  menu.refresh();
  CHECK(!on(menu, "file.open") && !on(menu, "file.save") && !on(menu, "file.log") && !on(menu, "file.diagnostics"));
  CHECK(on(menu, "file.quit") && on(menu, "settings.zoom"));

  // The keys: what is handled here and what is only shown (the system's own).
  CHECK(menu.keys().value(QStringLiteral("file.open")).toString() == QStringLiteral("Ctrl+O"));
  CHECK(menu.keys().value(QStringLiteral("strip.numbers")).toString() == QStringLiteral("F2"));
  CHECK(!menu.keys().contains(QStringLiteral("file.quit")));
  CHECK(menu.shown().value(QStringLiteral("file.quit")).toString() == QStringLiteral("Alt+F4"));
  CHECK(menu.shown().value(QStringLiteral("settings.check")).toString() == QStringLiteral("F5"));

  // The entries the QML asks for are the entries the rules know: a name that is in one and
  // not in the other would be an entry that never works or a rule nobody uses.
  QSet<QString> inScreens;
  const QRegularExpression name(QStringLiteral("\"((?:file|settings|language|help|strip)\\.[a-z]+)\""));
  const QDir dir(QStringLiteral(BACKHAUL_QML_DIR));
  for (const QString& file : dir.entryList({QStringLiteral("*.qml")})) {
    QFile f(dir.filePath(file));
    CHECK(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(f.readAll());
    for (auto it = name.globalMatch(text); it.hasNext();) inScreens.insert(it.next().captured(1));
  }
  QSet<QString> inRules;
  for (auto it = menu.enabled().constBegin(); it != menu.enabled().constEnd(); ++it) inRules.insert(it.key());
  for (const QString& id : inRules) {
    if (!inScreens.contains(id)) std::printf("not used in any screen: %s\n", qPrintable(id));
    CHECK(inScreens.contains(id));
  }
  for (const QString& id : inScreens) {
    if (!inRules.contains(id)) std::printf("not in the rules: %s\n", qPrintable(id));
    CHECK(inRules.contains(id));
  }

  if (testing::failures() == 0) std::printf("menu_state_tests: all passed\n");
  return testing::failures() == 0 ? 0 : 1;
}
