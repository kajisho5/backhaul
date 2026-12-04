#include "slot_model.h"
#include "dictionary_translator.h"

#include <QFileInfo>
#include <QUrl>
#include <algorithm>

#include "core/slot_order.h"

using backhaul::SlotDecision;
using backhaul::UiState;
using backhaul::VideoOut;

SlotModel::SlotModel(QObject* parent) : QAbstractListModel(parent) {}

int SlotModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QString SlotModel::stateKey(UiState s) {
  switch (s) {
    case UiState::Unassigned: return QStringLiteral("unassigned");
    case UiState::Ok: return QStringLiteral("ok");
    case UiState::CameraOff: return QStringLiteral("camoff");
    case UiState::Muted: return QStringLiteral("mute");
    case UiState::Unstable: return QStringLiteral("unstable");
    case UiState::Lost: return QStringLiteral("lost");
  }
  return QString();
}

QString SlotModel::stateText(UiState s) {
  switch (s) {
    case UiState::Unassigned: return T("未割り当て");
    case UiState::Ok: return T("正常");
    case UiState::CameraOff: return T("カメラオフ");
    case UiState::Muted: return T("ミュート");
    case UiState::Unstable: return T("回線不安定");
    case UiState::Lost: return T("切断");
  }
  return QString();
}

QVariant SlotModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size()) return {};
  const SlotRow& r = rows_[index.row()];
  const SlotDecision d = backhaul::decide(r.situation);
  const bool share = r.situation.kind == backhaul::SlotKind::Share;

  switch (role) {
    case NumberRole: return r.number;
    case LabelRole: return r.label;
    case ZoomNameRole: return r.zoomName;
    case StateRole: return stateKey(d.ui);
    case StateTextRole: return stateText(d.ui);
    case AlsoMutedRole: return d.uiMuted;
    case VideoOutRole:
      switch (d.video) {
        case VideoOut::Black: return QStringLiteral("black");
        case VideoOut::Live: return QStringLiteral("live");
        case VideoOut::NameCard: return QStringLiteral("card");
        case VideoOut::Freeze: return QStringLiteral("freeze");
        case VideoOut::Image: return QStringLiteral("image");
      }
      return {};
    case IsShareRole: return share;
    case SizeTextRole:
      if (d.video == VideoOut::Live && r.width > 0) return QStringLiteral("%1×%2").arg(r.width).arg(r.height);
      if (d.video == VideoOut::NameCard) return T("名前カード");
      if (d.video == VideoOut::Freeze) return T("静止");
      if (d.video == VideoOut::Image) return T("差し替え画像");
      return share ? T("共有なし") : T("映像なし");
    case DetailTextRole:
      if (d.video != VideoOut::Live) return QString();
      if (share) return r.cropTo169 ? T("16:9に切り取り") : T("全体を表示");
      return r.fps > 0 ? T("%1コマ").arg(r.fps) : QString();
    case LevelRole: return d.audio ? r.level : 0.0;
    case GainRole: return r.gainDb;
    case DelayRole: return r.delayMs;
    case DisplayRole: return r.display;
    case ChannelTextRole: return channelText(r.channels);
    case ChannelsRole: return static_cast<int>(r.channels);
    case CropRole: return share && r.cropTo169;
    case FreezeOnLossRole: return r.situation.onDisconnect == backhaul::DisconnectPolicy::Freeze;
    case HeldRole: return r.held;
    case AutoLevelRole: return r.autoLevel;
    case AutoTargetRole: return r.autoTargetDb;
    case BrightnessRole: return r.colour.brightnessPct;
    case ContrastRole: return r.colour.contrastPct;
    case VideoDelayRole: return r.videoDelayMs;
    case OnAirRole: return !r.display.isEmpty();
    case RotationRole: return static_cast<int>(r.rotation);
    case LossPolicyRole:
      return r.situation.onDisconnect == backhaul::DisconnectPolicy::Freeze ? 0
             : r.situation.onDisconnect == backhaul::DisconnectPolicy::NameCard ? 1 : 2;
    case LossImageSetRole: return !r.lossImage.isEmpty();
    case LossImageNameRole: return QFileInfo(r.lossImage).fileName();
    case LossImageLineRole: return r.lossImage.isEmpty() ? QString() : replaceImageLine(r.lossInfo);
    case LossImageProblemRole: return !r.lossImage.isEmpty() && !r.lossInfo.usable();
    case LossImageUrlRole: return r.lossInfo.usable() ? QUrl::fromLocalFile(r.lossImage).toString() : QString();
    case GridRowRole:
    case GridColumnRole: {
      int before = 0;  // tiles of the same kind earlier in the list
      for (int i = 0; i < index.row(); ++i) {
        if ((rows_[i].situation.kind == backhaul::SlotKind::Share) == share) ++before;
      }
      if (role == GridRowRole) return share ? before : before / 2;
      return share ? 2 : before % 2;
    }
  }
  return {};
}

QHash<int, QByteArray> SlotModel::roleNames() const {
  return {
      {NumberRole, "number"},       {LabelRole, "label"},         {ZoomNameRole, "zoomName"},
      {StateRole, "state"},         {StateTextRole, "stateText"}, {AlsoMutedRole, "alsoMuted"},
      {VideoOutRole, "videoOut"},   {IsShareRole, "isShare"},     {SizeTextRole, "sizeText"},
      {DetailTextRole, "detailText"}, {LevelRole, "level"},       {GainRole, "gainDb"},
      {DelayRole, "delayMs"},       {DisplayRole, "display"},     {ChannelTextRole, "channelText"},
      {ChannelsRole, "channels"},
      {FreezeOnLossRole, "freezeOnLoss"}, {GridRowRole, "gridRow"}, {GridColumnRole, "gridColumn"},
      {CropRole, "crop"},           {HeldRole, "held"},
      {AutoLevelRole, "autoLevel"}, {AutoTargetRole, "autoTargetDb"},
      {BrightnessRole, "brightnessPct"}, {ContrastRole, "contrastPct"},
      {OnAirRole, "onAir"},         {RotationRole, "rotation"},
      {LossPolicyRole, "lossPolicy"}, {LossImageSetRole, "lossImageSet"}, {LossImageNameRole, "lossImageName"},
      {LossImageLineRole, "lossImageLine"}, {LossImageProblemRole, "lossImageProblem"}, {LossImageUrlRole, "lossImageUrl"},
      {VideoDelayRole, "videoDelayMs"},
  };
}

void SlotModel::setRows(QVector<SlotRow> rows) {
  beginResetModel();
  rows_ = std::move(rows);
  endResetModel();
  emit countsChanged();
}

void SlotModel::insertRow(int at, SlotRow row) {
  if (at < 0 || at > rows_.size()) return;
  beginInsertRows(QModelIndex(), at, at);
  rows_.insert(at, std::move(row));
  endInsertRows();
  emit countsChanged();
  // Tiles after the new one move, so their grid position changes too.
  if (at + 1 < rows_.size()) emit dataChanged(index(at + 1), index(static_cast<int>(rows_.size()) - 1));
}

bool SlotModel::moveRow(int from, int to) {
  const int count = static_cast<int>(rows_.size());
  if (!backhaul::isRealMove(from, to, count)) return false;
  // Qt wants the place the row is put in front of, counted before it is taken out.
  if (!beginMoveRows(QModelIndex(), from, from, QModelIndex(), to > from ? to + 1 : to)) return false;
  rows_.move(from, to);
  endMoveRows();
  // Tiles between the two places change their grid position.
  emit dataChanged(index(std::min(from, to)), index(std::max(from, to)), {GridRowRole, GridColumnRole});
  return true;
}

void SlotModel::setLevel(int row, double level) {
  if (row < 0 || row >= rows_.size()) return;
  rows_[row].level = level;
  const QModelIndex i = index(row);
  emit dataChanged(i, i, {LevelRole});
}

QString SlotModel::channelText(quint32 channels) {
  QString text;
  for (int ch = 1; ch <= 32; ++ch) {
    if ((channels & (quint32{1} << (ch - 1))) == 0) continue;
    text += text.isEmpty() ? QStringLiteral("ch %1").arg(ch) : QStringLiteral("・%1").arg(ch);
  }
  return text;
}

int SlotModel::shareCount() const {
  int n = 0;
  for (const SlotRow& r : rows_) {
    if (r.situation.kind == backhaul::SlotKind::Share) ++n;
  }
  return n;
}

int SlotModel::stoppedCount() const {
  return static_cast<int>(std::count_if(rows_.begin(), rows_.end(), [](const SlotRow& r) {
    return backhaul::decide(r.situation).ui == UiState::Lost;
  }));
}

namespace {

int countAmong(const QVector<SlotRow>& rows, const QVariantList& picked, UiState state) {
  QVector<int> seen;
  for (const QVariant& v : picked) {
    bool ok = false;
    const int row = v.toInt(&ok);
    if (!ok || row < 0 || row >= rows.size() || seen.contains(row)) continue;
    seen.push_back(row);
  }
  return static_cast<int>(std::count_if(seen.begin(), seen.end(), [&rows, state](int row) {
    return backhaul::decide(rows[row].situation).ui == state;
  }));
}

}  // namespace

int SlotModel::stoppedAmong(const QVariantList& rows) const { return countAmong(rows_, rows, UiState::Lost); }

int SlotModel::unsteadyAmong(const QVariantList& rows) const { return countAmong(rows_, rows, UiState::Unstable); }

int SlotModel::unsteadyCount() const {
  return static_cast<int>(std::count_if(rows_.begin(), rows_.end(), [](const SlotRow& r) {
    return backhaul::decide(r.situation).ui == UiState::Unstable;
  }));
}
