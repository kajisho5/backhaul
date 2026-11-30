// The "save snapshot" of a slot: what is written, where, and what is said when it cannot be.
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QTemporaryDir>

#include "app_state.h"
#include "check.h"
#include "frame_store.h"
#include "slot_model.h"
#include "snapshot_controller.h"

namespace {

qint64 fixedClock() { return 1796041800000LL; }  // the same second every time

QImage picture(int w, int h) {
  QImage image(w, h, QImage::Format_RGB32);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) image.setPixel(x, y, qRgb((x * 13) & 255, (y * 7) & 255, ((x + y) * 3) & 255));
  return image;
}

}  // namespace

int main(int argc, char* argv[]) {
  QGuiApplication qtApp(argc, argv);

  AppState app;
  app.loadDefaults();
  FrameStore frames;
  SnapshotController snap(app, frames);
  snap.setClock(&fixedClock);
  const int rowCount = app.slotList()->rows().size();
  CHECK(rowCount > 1);
  const QString number = app.slotList()->rows()[0].number;

  QTemporaryDir dir;
  CHECK(dir.isValid());

  {  // no picture: nothing to press, and asking anyway says why and writes nothing
    CHECK(snap.ready().size() == rowCount && snap.ready()[0].toBool() == false);
    app.setRecordFolder(dir.path());
    snap.save(0);
    CHECK(snap.failed()[0].toBool() && !snap.texts()[0].isEmpty());
    CHECK(QDir(dir.path()).entryList(QDir::Files).isEmpty());
  }
  {  // a picture arrives: the slot can be saved
    frames.put(0, picture(7, 5));  // odd size
    CHECK(snap.ready()[0].toBool() == true && snap.ready()[1].toBool() == false);
  }
  {  // no folder chosen yet / a folder that is gone: said, nothing written
    app.setRecordFolder(QString());
    snap.save(0);
    CHECK(snap.failed()[0].toBool() && !snap.texts()[0].isEmpty());
    app.setRecordFolder(dir.filePath(QStringLiteral("no-such-folder")));
    snap.save(0);
    CHECK(snap.failed()[0].toBool() && !snap.texts()[0].isEmpty());
    CHECK(QDir(dir.path()).entryList(QDir::Files).isEmpty());
  }
  {  // saved under the slot number and the time; the file is a PNG with the picture's size
    app.setRecordFolder(dir.path());
    snap.save(0);
    CHECK(!snap.failed()[0].toBool());
    const QString name = QStringLiteral("_") + number + QStringLiteral(".png");
    const QStringList files = QDir(dir.path()).entryList(QDir::Files);
    CHECK(files.size() == 1 && files[0].endsWith(name) && files[0].size() == 15 + name.size());
    QImage back;
    CHECK(back.load(dir.filePath(files.value(0))));
    CHECK(back.width() == 7 && back.height() == 5);
    const QImage want = picture(7, 5);
    bool same = true;
    for (int y = 0; y < 5; ++y)
      for (int x = 0; x < 7; ++x) same = same && (back.pixel(x, y) | 0xFF000000u) == (want.pixel(x, y) | 0xFF000000u);
    CHECK(same);
  }
  {  // asking again in the same second never replaces the first file
    snap.save(0);
    snap.save(0);
    const QStringList files = QDir(dir.path()).entryList(QDir::Files);
    CHECK(files.size() == 3);
    int plain = 0, second = 0, third = 0;
    for (const QString& f : files) {
      plain += f.endsWith(QStringLiteral("_") + number + QStringLiteral(".png")) ? 1 : 0;
      second += f.endsWith(QStringLiteral("_") + number + QStringLiteral("-2.png")) ? 1 : 0;
      third += f.endsWith(QStringLiteral("_") + number + QStringLiteral("-3.png")) ? 1 : 0;
    }
    CHECK(plain == 1 && second == 1 && third == 1);
  }
  {  // the show lock does not stop it: it changes nothing that was prepared
    app.setLocked(true);
    frames.put(0, picture(4, 4));
    snap.save(0);
    CHECK(!snap.failed()[0].toBool());
    CHECK(QDir(dir.path()).entryList(QDir::Files).size() == 4);
    app.setLocked(false);
  }
  {  // the picture going away turns the button off again
    frames.clear(0);
    CHECK(snap.ready()[0].toBool() == false);
  }
  {  // a slot that does not exist: nothing happens
    snap.save(-1);
    snap.save(9999);
    CHECK(QDir(dir.path()).entryList(QDir::Files).size() == 4);
  }
  return testing::failures() == 0 ? 0 : 1;
}
