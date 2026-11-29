// New projects from a template: each one is accepted by the same check as a project file,
// comes back the same after saving and opening, keeps what belongs to this PC, and does not
// trip over entries it does not know.
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "app_state.h"
#include "check.h"
#include "core/project_template.h"
#include "plugin_controller.h"
#include "project_controller.h"

namespace {

QString key(const char* text) { return QString::fromLatin1(text); }

// A PC that is already set up: devices, the Zoom meeting, the language.
void setUp(AppState& a) {
  a.loadDefaults();
  a.setAudioDeviceName(QStringLiteral("Sample Output"));
  a.setMeetingId(QStringLiteral("123 456 7890"));
  a.setJoinName(QStringLiteral("Sample Venue PC"));
  a.setLanguage(QStringLiteral("en"));
}

void testEachTemplate() {
  for (const backhaul::ProjectTemplate& t : backhaul::projectTemplates()) {
    const QString id = QString::fromUtf8(t.id.data(), static_cast<qsizetype>(t.id.size()));
    AppState a;
    setUp(a);
    const QJsonObject before = a.settingsJson();
    PluginController plugins(a, nullptr, nullptr, nullptr);
    ProjectController project(a, plugins, nullptr);

    CHECK(project.newFromTemplate(id));
    CHECK(!project.failed() && project.fileName().isEmpty());
    CHECK(project.message().contains(ProjectController::templateTitle(id)));

    // What the template decides.
    CHECK(a.role() == QString::fromLatin1(backhaul::keyOf(t.role)));
    CHECK(a.gridMode() == t.grid);
    const QJsonArray slotArray = a.settingsJson().value(QStringLiteral("slots")).toArray();
    CHECK(static_cast<std::size_t>(slotArray.size()) == t.entries.size());
    int shares = 0;
    for (qsizetype i = 0; i < slotArray.size() && static_cast<std::size_t>(i) < t.entries.size(); ++i) {
      const QJsonObject s = slotArray[i].toObject();
      CHECK(s.value(QStringLiteral("kind")).toString() == (t.entries[static_cast<std::size_t>(i)].share ? QStringLiteral("share") : QStringLiteral("person")));
      CHECK(!s.value(QStringLiteral("label")).toString().isEmpty());
      CHECK(s.value(QStringLiteral("zoomName")).toString().isEmpty());
      CHECK(s.value(QStringLiteral("channels")).toArray().size() == 1);
      shares += s.value(QStringLiteral("kind")).toString() == QStringLiteral("share");
    }
    CHECK(shares == 1);
    CHECK(a.settingsJson().value(QStringLiteral("outputs")).toArray().isEmpty());

    // What belongs to this PC stays.
    const QJsonObject after = a.settingsJson();
    for (const char* k : {"audio", "zoom", "return", "language", "look"}) {
      CHECK(after.value(key(k)) == before.value(key(k)));
    }

    // The same check as a file from disk: a second PC takes it, and it comes back the same.
    AppState b;
    CHECK(b.applySettings(after));
    CHECK(b.settingsJson() == after);
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("template.backhaul"));
    CHECK(project.saveTo(path));
    AppState c;
    PluginController otherPlugins(c, nullptr, nullptr, nullptr);
    ProjectController other(c, otherPlugins, nullptr);
    CHECK(other.openFrom(path));
    CHECK(c.settingsJson() == after);
  }
}

void testOldAndUnknownEntries() {
  const backhaul::ProjectTemplate* t = backhaul::findProjectTemplate("congress");
  CHECK(t != nullptr);
  if (t == nullptr) return;
  AppState a;
  setUp(a);

  // An old file (written before roles, outputs, the Zoom page and the plug-ins existed) with an
  // entry from a newer program: the template takes it and leaves the entry alone.
  QJsonObject old = a.settingsJson();
  for (const char* k : {"role", "roleScreen", "twoShot", "outputs", "gridScreen", "zoom", "return", "plugins", "look", "standbyText"}) {
    old.remove(key(k));
  }
  old[QStringLiteral("somethingNewer")] = QJsonObject{{QStringLiteral("x"), 1}};
  const QJsonObject made = ProjectController::settingsFromTemplate(old, *t);
  CHECK(made.value(QStringLiteral("somethingNewer")) == old.value(QStringLiteral("somethingNewer")));
  CHECK(made.value(QStringLiteral("audio")) == old.value(QStringLiteral("audio")));
  AppState b;
  CHECK(b.applySettings(made));
  CHECK(b.role() == QStringLiteral("all"));

  // The result is itself an ordinary project: a file with an unknown entry added to it still opens.
  QJsonObject withExtra = made;
  withExtra[QStringLiteral("somethingNewer")] = QStringLiteral("later");
  withExtra[QStringLiteral("zoom")] = QJsonObject{{QStringLiteral("meetingId"), QStringLiteral("")},
                                                  {QStringLiteral("name"), QStringLiteral("")},
                                                  {QStringLiteral("size"), QStringLiteral("auto")},
                                                  {QStringLiteral("extra"), true}};
  AppState c;
  CHECK(c.applySettings(withExtra));

  // The plug-in of the microphone stays; those of the slots (which are gone) do not.
  QJsonObject current = a.settingsJson();
  current[QStringLiteral("plugins")] = QJsonObject{{QStringLiteral("mic"), QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("Sample EQ")}}}},
                                                   {QStringLiteral("slots"), QJsonArray{QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("Sample Limiter")}}}}}};
  const QJsonObject plugged = ProjectController::settingsFromTemplate(current, *t);
  const QJsonObject kept = plugged.value(QStringLiteral("plugins")).toObject();
  CHECK(kept.value(QStringLiteral("mic")) == current.value(QStringLiteral("plugins")).toObject().value(QStringLiteral("mic")));
  CHECK(!kept.contains(QStringLiteral("slots")));
}

void testUnknownTemplate() {
  AppState a;
  setUp(a);
  PluginController plugins(a, nullptr, nullptr, nullptr);
  ProjectController project(a, plugins, nullptr);
  const QJsonObject before = a.settingsJson();
  CHECK(!project.newFromTemplate(QStringLiteral("nothing")) && project.failed());
  CHECK(!project.newFromTemplate(QString()) && project.failed());
  CHECK(a.settingsJson() == before);  // nothing was changed
  // After a template the name of the last saved file is forgotten, because this is a new project.
  QTemporaryDir dir;
  CHECK(project.saveTo(dir.filePath(QStringLiteral("a.backhaul"))) && !project.fileName().isEmpty());
  CHECK(project.newFromTemplate(QStringLiteral("stream")) && project.fileName().isEmpty());
}

}  // namespace

int main(int argc, char* argv[]) {
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QGuiApplication qt(argc, argv);
  testEachTemplate();
  testOldAndUnknownEntries();
  testUnknownTemplate();
  if (testing::failures() == 0) {
    std::printf("project_template_tests: all passed\n");
    return 0;
  }
  std::printf("%d check(s) failed\n", testing::failures());
  return 1;
}
