#include "frame_store.h"

#include <QMutexLocker>
#include <algorithm>
#include <chrono>

#include "core/slot_order.h"

FrameStore::FrameStore(QObject* parent) : QObject(parent) {
  timer_.setInterval(8);  // a held-back picture shows within a few milliseconds of its time
  timer_.setTimerType(Qt::PreciseTimer);
  connect(&timer_, &QTimer::timeout, this, &FrameStore::tick);
}

qint64 FrameStore::nowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void FrameStore::put(int slot, const QImage& image) {
  {
    const QMutexLocker lock(&mutex_);
    Entry& e = entries_[slot];
    // Every picture goes through the queue; with no delay it is due at once and shows right here.
    e.waiting.setDelayMs(slot >= 0 && slot < delays_.size() ? delays_[slot] : 0);
    e.waiting.push(nowMs(), image, static_cast<std::size_t>(image.sizeInBytes()));
    std::vector<QImage> due;
    e.waiting.takeDue(nowMs(), due);
    if (due.empty()) return;  // held back: the timer shows it when its time comes
    e.image = due.back();     // the newest one due; older ones due at the same moment are skipped
    e.count += static_cast<int>(due.size());
  }
  emit frameReady(slot);
}

QList<int> FrameStore::releaseDue(qint64 now) {  // mutex_ held
  QList<int> changed;
  for (auto it = entries_.begin(); it != entries_.end(); ++it) {
    std::vector<QImage> due;
    if (it->waiting.takeDue(now, due) == 0) continue;
    it->image = due.back();
    it->count += static_cast<int>(due.size());
    changed.push_back(it.key());
  }
  return changed;
}

void FrameStore::tick() {
  QList<int> changed;
  bool idle = false;
  {
    const QMutexLocker lock(&mutex_);
    changed = releaseDue(nowMs());
    idle = std::all_of(delays_.begin(), delays_.end(), [](int d) { return d == 0; });
    if (idle) {
      for (auto it = entries_.constBegin(); it != entries_.constEnd(); ++it) {
        if (!it->waiting.empty()) idle = false;
      }
    }
  }
  for (const int slot : changed) emit frameReady(slot);
  if (idle) timer_.stop();
}

void FrameStore::setDelays(const QVector<int>& delayMs) {
  bool any = false;
  {
    const QMutexLocker lock(&mutex_);
    delays_ = delayMs;
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
      const int slot = it.key();
      it->waiting.setDelayMs(slot >= 0 && slot < delays_.size() ? delays_[slot] : 0);
    }
    any = std::any_of(delays_.begin(), delays_.end(), [](int d) { return d > 0; });
  }
  if (any && !timer_.isActive()) timer_.start();  // when every delay is back to none, tick() lets the last pictures go and stops
}

QImage FrameStore::latest(int slot) const {
  const QMutexLocker lock(&mutex_);
  return entries_.value(slot).image;
}

void FrameStore::clear(int slot) {
  {
    const QMutexLocker lock(&mutex_);
    entries_.remove(slot);
  }
  emit frameReady(slot);
  emit cursorMoved(slot);
}

void FrameStore::clearAll() {
  QList<int> cleared;
  {
    const QMutexLocker lock(&mutex_);
    cleared = entries_.keys();
    entries_.clear();
  }
  for (const int slot : cleared) {
    emit frameReady(slot);
    emit cursorMoved(slot);
  }
}

void FrameStore::move(int from, int to, int count) {
  if (!backhaul::isRealMove(from, to, count)) return;
  {
    const QMutexLocker lock(&mutex_);
    QHash<int, Entry> moved;
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
      moved.insert(backhaul::positionAfterMove(it.key(), from, to, count), it.value());
    }
    entries_ = moved;
  }
  for (int slot = std::min(from, to); slot <= std::max(from, to); ++slot) {
    emit frameReady(slot);
    emit cursorMoved(slot);
  }
}

void FrameStore::putCursor(int slot, int x, int y) {
  bool changed = false;
  {
    const QMutexLocker lock(&mutex_);
    changed = entries_[slot].cursor.moved(x, y, nowMs());
  }
  if (changed) emit cursorMoved(slot);
}

void FrameStore::clearCursor(int slot) {
  {
    const QMutexLocker lock(&mutex_);
    const auto it = entries_.find(slot);
    if (it == entries_.end() || !it->cursor.seen()) return;
    it->cursor.clear();
  }
  emit cursorMoved(slot);
}

backhaul::CursorWatch FrameStore::cursor(int slot) const {
  const QMutexLocker lock(&mutex_);
  return entries_.value(slot).cursor;
}

int FrameStore::takeCount(int slot) {
  const QMutexLocker lock(&mutex_);
  const auto it = entries_.find(slot);
  if (it == entries_.end()) return 0;
  const int n = it->count;
  it->count = 0;
  return n;
}
