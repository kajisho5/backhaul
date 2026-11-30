// The newest picture of each slot, shared between the thread that receives video
// and the windows that show it.
#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QTimer>
#include <QVector>

#include "core/cursor_place.h"
#include "core/frame_delay.h"

class FrameStore : public QObject {
  Q_OBJECT
 public:
  explicit FrameStore(QObject* parent = nullptr);

  // Any thread.
  void put(int slot, const QImage& image);
  QImage latest(int slot) const;
  void clear(int slot);
  void clearAll();
  // The pictures follow their slots when one is moved from `from` to `to` (of `count` slots).
  void move(int from, int to, int count);
  // How long each slot holds its pictures back before they show (index = slot; missing = none).
  // Main thread. A slot that holds nothing back shows each picture the moment it comes.
  void setDelays(const QVector<int>& delayMs);
  // Pictures received for the slot since the last call (for the frame-rate display).
  int takeCount(int slot);
  // The pointer of the person sharing, for a slide slot (see core/cursor_place.h). Any thread.
  // Kept beside the picture but never drawn into it: a snapshot holds what arrived only.
  void putCursor(int slot, int x, int y);
  void clearCursor(int slot);  // also done by clear()
  backhaul::CursorWatch cursor(int slot) const;
  // The clock the pointer's times are kept in (steady, milliseconds).
  static qint64 nowMs();

 signals:
  void frameReady(int slot);
  void cursorMoved(int slot);  // the pointer of the slot moved, came or was cleared

 private:
  struct Entry {
    QImage image;  // the picture on show
    int count = 0;
    backhaul::FrameDelay<QImage> waiting;  // pictures held back, not yet on show
    backhaul::CursorWatch cursor;
  };
  // Moves the pictures whose time has come onto show. Returns the slots that changed.
  QList<int> releaseDue(qint64 nowMs);
  void tick();
  mutable QMutex mutex_;
  QHash<int, Entry> entries_;
  QVector<int> delays_;
  QTimer timer_;
};
