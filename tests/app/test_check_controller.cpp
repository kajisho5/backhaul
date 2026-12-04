// The check before the show as the settings page sees it: the sample result of the demo.
#include <QGuiApplication>
#include <QVariantMap>

#include "app_state.h"
#include "check.h"
#include "check_controller.h"
#include "demo_source.h"
#include "frame_store.h"
#include "meeting_controller.h"

namespace {

QVariantMap at(const CheckController& check, int i) { return check.items().at(i).toMap(); }

}  // namespace

int main(int argc, char* argv[]) {
  QGuiApplication qtApp(argc, argv);

  {  // the demo's sample result: every line carries the words of its own point
    AppState app;
    loadDemo(app);
    FrameStore frames;
    MeetingController meeting(app, frames, nullptr, nullptr);
    CheckController check(app, meeting, nullptr, nullptr, nullptr);
    check.showForPicture();
    const QVariantList items = check.items();
    CHECK(items.size() == 12);
    CHECK(check.badCount() == 1 && check.warnCount() == 3 && check.okCount() == 8);
    // In the order of the signal, each with its stage.
    const char* stages[] = {"net", "zoom", "zoom", "meeting", "slots", "video", "audio", "audio", "return", "pc", "pc", "pc"};
    for (int i = 0; i < 12 && i < items.size(); ++i) CHECK(at(check, i)[QStringLiteral("stage")].toString() == QLatin1String(stages[i]));
    // The line that once took its neighbour's words: the spare device speaks of the spare,
    // and the monitors speak of the monitors.
    CHECK(at(check, 7)[QStringLiteral("name")].toString() == QStringLiteral("予備の音声機器"));
    CHECK(at(check, 7)[QStringLiteral("text")].toString().contains(app.spareDeviceName()));
    CHECK(at(check, 7)[QStringLiteral("level")].toString() == QStringLiteral("warn"));
    CHECK(at(check, 5)[QStringLiteral("text")].toString().contains(QStringLiteral("HDMI 5")));
    CHECK(at(check, 8)[QStringLiteral("level")].toString() == QStringLiteral("bad"));
    CHECK(at(check, 6)[QStringLiteral("text")].toString().startsWith(app.property("audioDeviceName").toString()));
    // No line is left without words, and none joins its parts with a middle dot.
    for (const QVariant& v : items) {
      const QString text = v.toMap()[QStringLiteral("text")].toString();
      CHECK(!text.isEmpty());
      CHECK(!text.contains(QChar(0x30FB)));
    }
  }

  if (testing::failures() == 0) {
    std::printf("all check controller tests passed\n");
    return 0;
  }
  std::printf("%d check(s) failed\n", testing::failures());
  return 1;
}
