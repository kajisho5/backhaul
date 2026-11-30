// Where the arrow for the sharer's pointer goes over one slot's picture (#61). Draws nothing
// itself: it works out the tip and size (core/cursor_place.h) and the arrow drawn inside it
// in QML follows them. The picture itself is never drawn on.
#pragma once

#include <QQuickItem>
#include <QTimer>

class FrameStore;

class CursorItem : public QQuickItem {
  Q_OBJECT
  Q_PROPERTY(int slot READ slot WRITE setSlot NOTIFY inputsChanged)
  // The same as the FrameItem below it: cut to fill, and the quarter turn (0 none, 1 right, 2 left).
  Q_PROPERTY(bool crop READ crop WRITE setCrop NOTIFY inputsChanged)
  Q_PROPERTY(int rotation READ rotation WRITE setRotation NOTIFY inputsChanged)
  // Asked for and the share is running (not the last picture held).
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY inputsChanged)
  Q_PROPERTY(bool shown READ shown NOTIFY spotChanged)
  Q_PROPERTY(double tipX READ tipX NOTIFY spotChanged)
  Q_PROPERTY(double tipY READ tipY NOTIFY spotChanged)
  Q_PROPERTY(double arrowSize READ arrowSize NOTIFY spotChanged)

 public:
  explicit CursorItem(QQuickItem* parent = nullptr);

  // Set once at start-up, before any item is created (the same store as FrameItem's).
  static void setStore(FrameStore* store);

  int slot() const { return slot_; }
  void setSlot(int slot);
  bool crop() const { return crop_; }
  void setCrop(bool crop);
  int rotation() const { return rotation_; }
  void setRotation(int rotation);
  bool active() const { return active_; }
  void setActive(bool active);
  bool shown() const { return shown_; }
  double tipX() const { return tipX_; }
  double tipY() const { return tipY_; }
  double arrowSize() const { return size_; }

 signals:
  void inputsChanged();
  void spotChanged();

 protected:
  void geometryChange(const QRectF& now, const QRectF& before) override;

 private:
  void refresh();

  int slot_ = -1;
  bool crop_ = false;
  int rotation_ = 0;
  bool active_ = false;
  bool shown_ = false;
  double tipX_ = 0, tipY_ = 0, size_ = 0;
  QTimer hide_;  // goes off when a pointer left still is due to go away
};
