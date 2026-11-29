#include "frame_store.h"

#include <QMutexLocker>
#include <algorithm>

#include "core/slot_order.h"

FrameStore::FrameStore(QObject* parent) : QObject(parent) {}

void FrameStore::put(int slot, const QImage& image) {
  {
    const QMutexLocker lock(&mutex_);
    Entry& e = entries_[slot];
    e.image = image;
    ++e.count;
  }
  emit frameReady(slot);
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
}

void FrameStore::clearAll() {
  QList<int> cleared;
  {
    const QMutexLocker lock(&mutex_);
    cleared = entries_.keys();
    entries_.clear();
  }
  for (const int slot : cleared) emit frameReady(slot);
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
  for (int slot = std::min(from, to); slot <= std::max(from, to); ++slot) emit frameReady(slot);
}

int FrameStore::takeCount(int slot) {
  const QMutexLocker lock(&mutex_);
  const auto it = entries_.find(slot);
  if (it == entries_.end()) return 0;
  const int n = it->count;
  it->count = 0;
  return n;
}
