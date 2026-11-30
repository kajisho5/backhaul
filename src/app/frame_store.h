// The newest picture of each slot, shared between the thread that receives video
// and the windows that show it.
#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QTimer>
#include <QVector>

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

 signals:
  void frameReady(int slot);

 private:
  struct Entry {
    QImage image;  // the picture on show
    int count = 0;
    backhaul::FrameDelay<QImage> waiting;  // pictures held back, not yet on show
  };
  // Moves the pictures whose time has come onto show. Returns the slots that changed.
  QList<int> releaseDue(qint64 nowMs);
  void tick();
  static qint64 nowMs();
  mutable QMutex mutex_;
  QHash<int, Entry> entries_;
  QVector<int> delays_;
  QTimer timer_;
};
