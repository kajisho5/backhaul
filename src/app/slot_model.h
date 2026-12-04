// The list of slots as the operator screen sees it.
#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QVector>

#include "core/colour_adjust.h"
#include "core/aspect_fit.h"
#include "core/slot_output.h"
#include "replace_image.h"

struct SlotRow {
  QString number;        // "1", "2", ... or "S" for the slide
  QString label;         // on-air name
  QString zoomName;      // who is assigned (empty = nobody)
  quint32 userId = 0;    // the meeting's number for that person while they are present
  backhaul::SlotSituation situation;
  int width = 0;         // picture size currently arriving (0 = none)
  int height = 0;
  int fps = 0;
  bool cropTo169 = false;  // slide only: cut to 16:9
  bool cursorArrow = false;  // slide only: an arrow where the sharer's pointer is (#61); off = as before
  backhaul::Rotation rotation = backhaul::Rotation::None;  // the picture is turned a quarter before it is shown
  double level = 0.0;      // meter, 0..1
  double gainDb = 0.0;
  bool held = false;     // the operator keeps this slot's sound from going out (it still arrives)
  int delayMs = 0;
  int videoDelayMs = 0;  // the picture is held back this long to line it up with a later sound (people only)
  bool autoLevel = false;  // the sound is brought to a target loudness by itself (AutoLevel)
  int autoTargetDb = -20;  // that target, dBFS (RMS)
  backhaul::ColourAdjust colour;  // brightness and contrast of this slot's picture (standard: none)
  QString lossImage;     // the picture chosen to show when the line drops (path; empty = none chosen)
  ReplaceImageInfo lossInfo;  // what was found out about that file last time it was looked at
  QString display;       // e.g. "HDMI 2"
  quint32 channels = 0;  // audio output channels: bit 0 = ch 1, bit 1 = ch 2, ...
};

class SlotModel : public QAbstractListModel {
  Q_OBJECT
  // How many slots have stopped (the line is gone) and how many are unsteady, for the top bar.
  Q_PROPERTY(int stoppedCount READ stoppedCount NOTIFY countsChanged)
  Q_PROPERTY(int unsteadyCount READ unsteadyCount NOTIFY countsChanged)
 public:
  enum Role {
    NumberRole = Qt::UserRole + 1,
    LabelRole,
    ZoomNameRole,
    StateRole,        // "unassigned" | "ok" | "camoff" | "mute" | "unstable" | "lost"
    StateTextRole,    // the same in words
    AlsoMutedRole,
    VideoOutRole,     // "black" | "live" | "card" | "freeze"
    IsShareRole,
    SizeTextRole,     // "1920×1080", "カメラオフ", ...
    DetailTextRole,   // "30コマ", "16:9に切り取り", ...
    LevelRole,
    GainRole,
    DelayRole,
    DisplayRole,
    ChannelTextRole,  // "ch 1", "ch 1、3", or empty when the slot goes nowhere
    ChannelsRole,     // the same as a bit mask (bit 0 = ch 1)
    FreezeOnLossRole,
    GridRowRole,     // where the tile sits: people fill the two left columns,
    GridColumnRole,  // slides stack in the right column
    CropRole,        // slide only: cut to 16:9
    HeldRole,        // the operator keeps its sound from going out
    AutoLevelRole,   // the sound is brought to a target loudness by itself
    AutoTargetRole,  // ...this one, dBFS
    BrightnessRole,  // picture brightness, percent (-20..+20)
    ContrastRole,    // picture contrast, percent (80..120)
    OnAirRole,       // its picture is on a monitor that is an output (the tally)
    RotationRole,    // 0 = as it comes, 1 = turned right, 2 = turned left
    LossPolicyRole,        // when the line drops: 0 = hold the last picture, 1 = name card, 2 = the chosen image
    LossImageSetRole,      // an image file has been chosen
    LossImageNameRole,     // its file name
    LossImageLineRole,     // its size, or what is wrong with it
    LossImageProblemRole,  // it cannot be shown
    LossImageUrlRole,      // file:// address of it while it can be shown (else empty)
    VideoDelayRole,        // how long the picture is held back, ms (0..500)
  };

  explicit SlotModel(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  void setRows(QVector<SlotRow> rows);
  const QVector<SlotRow>& rows() const { return rows_; }
  // Applies `change` to one row and tells the views. Returns false for a bad index.
  template <typename F>
  bool update(int row, F change) {
    if (row < 0 || row >= rows_.size()) return false;
    change(rows_[row]);
    const QModelIndex i = index(row);
    emit dataChanged(i, i);
    emit countsChanged();
    return true;
  }

  void insertRow(int at, SlotRow row);
  // The row at `from` is taken out and put back so that it stands at `to`. False for a bad index.
  bool moveRow(int from, int to);
  // Meter only: tells the views about the level and nothing else.
  void setLevel(int row, double level);

  // Row in the right column just below the last slide (where the return tile goes).
  int shareCount() const;
  // Slots whose state is "lost" / "unstable" (see StateRole).
  int stoppedCount() const;
  int unsteadyCount() const;
  // The same counts over the given rows only (the rows a single-output role or the sound role
  // shows). Rows out of range are left out, and a row given twice counts once. The top bar
  // reads `stoppedCount` beside these so that it asks again when a state changes.
  Q_INVOKABLE int stoppedAmong(const QVariantList& rows) const;
  Q_INVOKABLE int unsteadyAmong(const QVariantList& rows) const;

 signals:
  void countsChanged();

 public:
  static QString stateKey(backhaul::UiState s);
  static QString stateText(backhaul::UiState s);
  static QString channelText(quint32 channels);

 private:
  QVector<SlotRow> rows_;
};
