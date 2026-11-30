// "Save snapshot" of one slot: the newest picture of the slot is written as a PNG into the
// folder the operator chose for recordings. Nothing is prepared or changed by it, so it
// also works while the show lock is on.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

class AppState;
class FrameStore;

class SnapshotController : public QObject {
  Q_OBJECT
  // Per slot row: whether a picture is there to save (the button is off otherwise).
  Q_PROPERTY(QVariantList ready READ ready NOTIFY changed)
  // Per slot row: the line under the button (what was saved, or why it could not be), and
  // whether that line is a problem. Empty until something was asked for.
  Q_PROPERTY(QStringList texts READ texts NOTIFY changed)
  Q_PROPERTY(QVariantList failed READ failed NOTIFY changed)

 public:
  SnapshotController(AppState& app, FrameStore& frames, QObject* parent = nullptr);

  QVariantList ready() const { return ready_; }
  QStringList texts() const { return texts_; }
  QVariantList failed() const { return failed_; }

  // Writes the slot's newest picture to a new file. The reason is shown (texts) when it fails;
  // a file that already exists is never replaced.
  Q_INVOKABLE void save(int row);

  // For tests: the clock the file name is made from (milliseconds since 1970).
  void setClock(qint64 (*clock)()) { clock_ = clock; }

 signals:
  void changed();

 private:
  void refresh();
  void setLine(int row, const QString& text, bool failed);
  qint64 nowMs() const;

  AppState& app_;
  FrameStore& frames_;
  QVariantList ready_;
  QStringList texts_;
  QVariantList failed_;
  qint64 (*clock_)() = nullptr;
};
