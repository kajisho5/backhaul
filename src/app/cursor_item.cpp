#include "cursor_item.h"

#include "core/cursor_place.h"
#include "frame_store.h"

namespace {
FrameStore* g_store = nullptr;
}

void CursorItem::setStore(FrameStore* store) { g_store = store; }

CursorItem::CursorItem(QQuickItem* parent) : QQuickItem(parent) {
  hide_.setSingleShot(true);
  connect(&hide_, &QTimer::timeout, this, &CursorItem::refresh);
  if (g_store != nullptr) {
    // Both come from the video thread; they are delivered on this one.
    connect(g_store, &FrameStore::cursorMoved, this, [this](int slot) {
      if (slot == slot_) refresh();
    });
    connect(g_store, &FrameStore::frameReady, this, [this](int slot) {  // the picture's size may have changed
      if (slot == slot_ && active_) refresh();
    });
  }
}

void CursorItem::setSlot(int slot) {
  if (slot == slot_) return;
  slot_ = slot;
  emit inputsChanged();
  refresh();
}

void CursorItem::setCrop(bool crop) {
  if (crop == crop_) return;
  crop_ = crop;
  emit inputsChanged();
  refresh();
}

void CursorItem::setRotation(int rotation) {
  if (rotation < 0 || rotation > 2 || rotation == rotation_) return;
  rotation_ = rotation;
  emit inputsChanged();
  refresh();
}

void CursorItem::setActive(bool active) {
  if (active == active_) return;
  active_ = active;
  emit inputsChanged();
  refresh();
}

void CursorItem::geometryChange(const QRectF& now, const QRectF& before) {
  QQuickItem::geometryChange(now, before);
  if (now.size() != before.size()) refresh();
}

void CursorItem::refresh() {
  backhaul::CursorSpot spot;
  if (g_store != nullptr && active_ && slot_ >= 0) {
    const backhaul::CursorWatch watch = g_store->cursor(slot_);
    const QSize picture = g_store->latest(slot_).size();  // no picture: nothing to point at
    backhaul::CursorScene scene;
    scene.arrowOn = true;  // `active` already says it was asked for and the share runs
    scene.live = true;
    scene.pictureW = picture.width();
    scene.pictureH = picture.height();
    scene.rotation = rotation_ == 1 ? backhaul::Rotation::Right90 : rotation_ == 2 ? backhaul::Rotation::Left90 : backhaul::Rotation::None;
    scene.outputW = width();
    scene.outputH = height();
    scene.mode = crop_ ? backhaul::FitMode::CropToFill : backhaul::FitMode::Letterbox;
    const qint64 now = FrameStore::nowMs();
    spot = backhaul::cursorOnOutput(watch, now, scene);
    const qint64 hidesAt = watch.hidesAtMs(now);
    if (spot.show && hidesAt > now) {
      hide_.start(static_cast<int>(hidesAt - now) + 1);
    } else {
      hide_.stop();
    }
  } else {
    hide_.stop();
  }
  if (spot.show == shown_ && spot.x == tipX_ && spot.y == tipY_ && spot.size == size_) return;
  shown_ = spot.show;
  tipX_ = spot.x;
  tipY_ = spot.y;
  size_ = spot.size;
  emit spotChanged();
}
