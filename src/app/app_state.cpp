#include "app_state.h"
#include "dictionary_translator.h"

#include <QFontDatabase>
#include <QJsonArray>
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/colour_adjust.h"
#include "core/frame_delay.h"
#include "core/route_matrix.h"
#include "core/slot_order.h"
#include "file_pick.h"
#include "system_facts.h"

namespace {

// First family from `wanted` that this PC has; otherwise the system default.
QString pickFamily(const QStringList& wanted, QFontDatabase::SystemFont fallback) {
  const QStringList have = QFontDatabase::families();
  for (const QString& f : wanted) {
    if (have.contains(f)) return f;
  }
  return QFontDatabase::systemFont(fallback).family();
}

constexpr double kMinGainDb = -60.0;
constexpr double kMaxGainDb = 12.0;
constexpr int kMaxDelayMs = 2000;
constexpr int kMinAutoTargetDb = -30;  // the same as AutoLevel::kMinTargetDb / kMaxTargetDb
constexpr int kMaxAutoTargetDb = -10;
constexpr int kDefaultAutoTargetDb = -20;
constexpr int kMaxShareSlots = 4;
constexpr int kMaxChannels = 32;
constexpr int kMaxRememberedScreens = 64;

bool isShare(const SlotRow& r) { return r.situation.kind == backhaul::SlotKind::Share; }

QString cleanName(const QString& raw) {
  return QString::fromStdString(backhaul::cleanChannelName(raw.toStdString()));
}

// The names as a list that stops at the last name (nothing is written when there is none).
QJsonArray namesJson(const QStringList& names) {
  int last = -1;
  for (int i = 0; i < names.size(); ++i) {
    if (!names[i].isEmpty()) last = i;
  }
  QJsonArray out;
  for (int i = 0; i <= last; ++i) out.push_back(names[i]);
  return out;
}

QJsonArray channelsJson(quint32 mask) {
  QJsonArray channels;
  for (int ch = 1; ch <= kMaxChannels; ++ch) {
    if ((mask & (quint32{1} << (ch - 1))) != 0) channels.push_back(ch);
  }
  return channels;
}

// An array of at most kMaxChannels strings, cleaned and padded to kMaxChannels. False when it is anything else.
bool parseNames(const QJsonValue& value, QStringList* out) {
  if (!value.isArray()) return false;
  const QJsonArray array = value.toArray();
  if (array.size() > kMaxChannels) return false;
  QStringList names;
  for (const QJsonValue& v : array) {
    if (!v.isString()) return false;
    names.push_back(cleanName(v.toString()));
  }
  while (names.size() < kMaxChannels) names.push_back(QString());
  *out = names;
  return true;
}

bool parseChannelMask(const QJsonValue& value, quint32* out) {
  if (!value.isArray()) return false;
  quint32 mask = 0;
  for (const QJsonValue& ch : value.toArray()) {
    const int n = ch.toInt(0);
    if (!ch.isDouble() || n < 1 || n > kMaxChannels) return false;
    mask |= quint32{1} << (n - 1);
  }
  *out = mask;
  return true;
}

constexpr int kMaxProfileRows = 20;  // person slots and slide slots together

}  // namespace

AppState::AppState(QObject* parent) : QObject(parent) {
  sans_ = pickFamily({QStringLiteral("Noto Sans JP"), QStringLiteral("Noto Sans CJK JP"), QStringLiteral("Yu Gothic UI"),
                      QStringLiteral("Meiryo UI")},
                     QFontDatabase::GeneralFont);
  mono_ = pickFamily({QStringLiteral("JetBrains Mono"), QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"),
                      QStringLiteral("DejaVu Sans Mono")},
                     QFontDatabase::FixedFont);
  connect(&slots_, &QAbstractItemModel::dataChanged, this, [this] { refreshTwoShotSplit(); });
  connect(&slots_, &QAbstractItemModel::modelReset, this, [this] { refreshTwoShotSplit(); });
  tagTimer_.setSingleShot(true);
  tagTimer_.setInterval(backhaul::kTagFlashMs);
  connect(&tagTimer_, &QTimer::timeout, this, [this] { emit changed(); });
}

void AppState::setRole(const QString& key) {
  backhaul::Role role = role_;
  if (!backhaul::roleFromKey(key.toStdString(), &role) || role == role_) return;
  role_ = role;
  if (role_ == backhaul::Role::TwoShot && slots_.rows().size() - slots_.shareCount() < 2) addPersonSlot();
  if (role_ == backhaul::Role::Slide && shareRow() < 0) {  // a slide PC needs a slide slot
    SlotRow slide;
    slide.number = QStringLiteral("S");
    slide.label = T("スライド");
    slide.situation.kind = backhaul::SlotKind::Share;
    slide.cropTo169 = true;
    slots_.insertRow(static_cast<int>(slots_.rows().size()), slide);
    participants_.setSlotNumbers(slotNumbers());
  }
  if (!slotActive(selected_)) setSelected(0);
  // Slots the new role does not use hold nobody. Their Zoom names stay, so the people
  // come back by name when the role uses those slots again.
  for (int i = 0; i < slots_.rows().size(); ++i) {
    const SlotRow& row = slots_.rows()[i];
    if (isShare(row) || slotActive(i) || (!row.situation.assigned && row.userId == 0)) continue;
    participants_.clearSlot(i);
    slots_.update(i, [](SlotRow& r) {
      r.userId = 0;
      r.situation.assigned = r.situation.connected = false;
      r.situation.videoOn = r.situation.audioOn = r.situation.hasLastFrame = r.situation.unstable = false;
      r.width = r.height = r.fps = 0;
      r.level = 0.0;
    });
  }
  refreshDisplays();
  refreshTwoShotSplit();
  emit roleChanged();
  emit changed();
  emit settingsEdited();
}

bool AppState::slotActive(int row) const {
  if (row < 0 || row >= slots_.rows().size()) return false;
  if (isShare(slots_.rows()[row])) return backhaul::usesShare(role_) && row == shareRow();
  if (!backhaul::usesPeople(role_)) return false;
  const int people = backhaul::personSlotsOf(role_);
  // People come first in the list, so the role's slots are simply the first rows.
  return people == 0 || row < people;
}

int AppState::shareRow() const {
  for (int i = 0; i < slots_.rows().size(); ++i) {
    if (isShare(slots_.rows()[i])) return i;
  }
  return -1;
}

int AppState::roleRow() const { return role_ == backhaul::Role::Slide ? shareRow() : 0; }

void AppState::setTwoShotFill(bool fill) {
  if (fill == twoShotFill_) return;
  twoShotFill_ = fill;
  emit changed();
  emit settingsEdited();
}

void AppState::setTwoShotSolo(bool solo) {
  if (solo == twoShotSolo_) return;
  twoShotSolo_ = solo;
  refreshTwoShotSplit();
  emit changed();
  emit settingsEdited();
}

void AppState::swapTwoShot() {
  twoShotSwapped_ = !twoShotSwapped_;
  refreshTwoShotSplit();
  emit changed();
  emit settingsEdited();
}

void AppState::refreshTwoShotSplit() {
  auto hasPicture = [this](int row) {
    if (row < 0 || row >= slots_.rows().size()) return false;
    const QString out = slots_.data(slots_.index(row), SlotModel::VideoOutRole).toString();
    return out == QStringLiteral("live") || out == QStringLiteral("freeze");
  };
  int split = 0;
  if (role_ == backhaul::Role::TwoShot) {
    switch (backhaul::twoShotSplit(hasPicture(twoShotLeft()), hasPicture(twoShotRight()), twoShotSolo_)) {
      case backhaul::TwoShotSplit::Both: split = 0; break;
      case backhaul::TwoShotSplit::LeftOnly: split = 1; break;
      case backhaul::TwoShotSplit::RightOnly: split = 2; break;
    }
  }
  if (split == twoShotSplit_) return;
  twoShotSplit_ = split;
  emit changed();
}

QVector<int> AppState::pickRows() const {
  QVector<int> rows;
  const auto& people = participants_.rows();
  for (int i = 0; i < people.size(); ++i) {
    if (!people[i].isSelf) rows.push_back(i);
  }
  return rows;
}

QStringList AppState::pickNames() const {
  QStringList names{T("（だれも出さない）")};
  for (const int row : pickRows()) names.push_back(participants_.rows()[row].name);
  return names;
}

int AppState::pickOfSlot(int slotRow) const {
  const QVector<int> rows = pickRows();
  for (int i = 0; i < rows.size(); ++i) {
    if (participants_.rows()[rows[i]].slot == slotRow) return i + 1;
  }
  return 0;
}

void AppState::pickForSlot(int slotRow, int pick) {
  const QVector<int> rows = pickRows();
  if (pick < 0 || pick > rows.size() || !slotActive(slotRow) || isShare(slots_.rows()[slotRow])) return;
  if (pick > 0) {
    assignTo(slotRow, rows[pick - 1]);
    return;
  }
  participants_.clearSlot(slotRow);
  slots_.update(slotRow, [](SlotRow& r) {
    r.zoomName.clear();
    r.userId = 0;
    r.situation.assigned = r.situation.connected = false;
    r.situation.videoOn = r.situation.audioOn = r.situation.hasLastFrame = false;
    r.width = r.height = r.fps = 0;
    r.level = 0.0;
  });
  emit changed();
  emit settingsEdited();
  emit assignmentsChanged();
}

int AppState::roleOutputChoice() const {
  const QVector<int> rows = outputRows();
  for (int i = 0; i < rows.size(); ++i) {
    if (screens_[rows[i]].key == roleScreen_) return i + 1;
  }
  return 0;
}

void AppState::setRoleOutputChoice(int choice) {
  const QVector<int> rows = outputRows();
  if (choice < 0 || choice > rows.size()) return;
  const QString key = choice == 0 ? QString() : screens_[rows[choice - 1]].key;
  if (key == roleScreen_) return;
  roleScreen_ = key;
  refreshDisplays();
  emit changed();
  emit settingsEdited();
}

void AppState::setGridMode(bool on) {
  if (gridMode_ == on) return;
  gridMode_ = on;
  emit changed();
}

void AppState::setSelected(int row) {
  if (row < 0 || row >= slots_.rows().size() || row == selected_) return;
  selected_ = row;
  emit selectedChanged();
}

void AppState::edited(int row) {
  if (row >= 0 && row < slots_.rows().size()) emit settingsEdited();
}

void AppState::nudgeGain(int row, int steps) {
  slots_.update(row, [steps](SlotRow& r) {
    r.gainDb = std::clamp(std::round((r.gainDb + 0.5 * steps) * 2.0) / 2.0, kMinGainDb, kMaxGainDb);
  });
  edited(row);
}

void AppState::nudgeDelay(int row, int steps) {
  slots_.update(row, [steps](SlotRow& r) { r.delayMs = std::clamp(r.delayMs + 10 * steps, 0, kMaxDelayMs); });
  edited(row);
}

void AppState::nudgeVideoDelay(int row, int steps) {
  if (row < 0 || row >= slots_.rows().size() || slots_.rows()[row].situation.kind == backhaul::SlotKind::Share) return;
  slots_.update(row, [steps](SlotRow& r) {
    r.videoDelayMs = backhaul::clampVideoDelayMs(static_cast<long long>(r.videoDelayMs) + static_cast<long long>(backhaul::kVideoDelayStepMs) * steps);
  });
  edited(row);
}

void AppState::setFreezeOnLoss(int row, bool freeze) {
  slots_.update(row, [freeze](SlotRow& r) {
    r.situation.onDisconnect = freeze ? backhaul::DisconnectPolicy::Freeze : backhaul::DisconnectPolicy::NameCard;
  });
  edited(row);
}

namespace {
void lookAtLossImage(SlotRow& r) {
  r.lossInfo = inspectReplaceImage(r.lossImage);
  r.situation.imageUsable = r.lossInfo.usable();
}
}  // namespace

void AppState::setLossPolicy(int row, int policy) {
  if (row < 0 || row >= slots_.rows().size() || policy < 0 || policy > 2) return;
  if (slots_.rows()[row].situation.kind == backhaul::SlotKind::Share && policy == 2) return;  // a slide has no stand-in image
  if (policy == 2) {
    if (!slots_.rows()[row].lossInfo.usable()) chooseLossImage(row);
    if (!slots_.rows()[row].lossInfo.usable()) return;  // nothing usable was chosen: stay as it was
  }
  const backhaul::DisconnectPolicy p = policy == 0   ? backhaul::DisconnectPolicy::Freeze
                                       : policy == 1 ? backhaul::DisconnectPolicy::NameCard
                                                     : backhaul::DisconnectPolicy::Image;
  slots_.update(row, [p](SlotRow& r) { r.situation.onDisconnect = p; });
  edited(row);
}

void AppState::chooseLossImage(int row) {
  if (locked_ || row < 0 || row >= slots_.rows().size()) return;
  if (!imagePicker_ && !canPickFiles()) return;
  const QString path = imagePicker_ ? imagePicker_() : pickOpenFile(T("差し替え画像を選ぶ"), FileKind::Image);
  if (!path.isEmpty()) setLossImage(row, path);
}

void AppState::setLossImage(int row, const QString& path) {
  if (row < 0 || row >= slots_.rows().size() || path.isEmpty()) return;
  slots_.update(row, [&path](SlotRow& r) {
    r.lossImage = path.left(kMaxImagePathLength);
    lookAtLossImage(r);
  });
  edited(row);
}

void AppState::removeLossImage(int row) {
  if (locked_ || row < 0 || row >= slots_.rows().size() || slots_.rows()[row].lossImage.isEmpty()) return;
  slots_.update(row, [](SlotRow& r) {
    r.lossImage.clear();
    lookAtLossImage(r);
    if (r.situation.onDisconnect == backhaul::DisconnectPolicy::Image) r.situation.onDisconnect = backhaul::DisconnectPolicy::NameCard;
  });
  edited(row);
}

void AppState::lossImageCounts(int* chosen, int* missing) {
  *chosen = *missing = 0;
  for (int row = 0; row < slots_.rows().size(); ++row) {
    if (slots_.rows()[row].situation.onDisconnect != backhaul::DisconnectPolicy::Image) continue;
    // The file may have been moved since it was last looked at.
    if (slots_.rows()[row].lossInfo.usable() != inspectReplaceImage(slots_.rows()[row].lossImage).usable()) {
      slots_.update(row, [](SlotRow& r) { lookAtLossImage(r); });
    }
    ++*chosen;
    if (!slots_.rows()[row].lossInfo.usable()) ++*missing;
  }
}

void AppState::setHeld(int row, bool held) {
  if (row < 0 || row >= slots_.rows().size() || slots_.rows()[row].held == held) return;
  slots_.update(row, [held](SlotRow& r) { r.held = held; });
  edited(row);
}

void AppState::setRotation(int row, int rotation) {
  if (rotation < 0 || rotation > 2) return;
  const auto value = static_cast<backhaul::Rotation>(rotation);
  if (row < 0 || row >= slots_.rows().size() || slots_.rows()[row].rotation == value) return;
  slots_.update(row, [value](SlotRow& r) { r.rotation = value; });
  edited(row);
}

void AppState::setAutoLevel(int row, bool on) {
  if (row < 0 || row >= slots_.rows().size() || slots_.rows()[row].autoLevel == on) return;
  slots_.update(row, [on](SlotRow& r) { r.autoLevel = on; });
  edited(row);
}

void AppState::nudgeBrightness(int row, int steps) {
  slots_.update(row, [steps](SlotRow& r) {
    r.colour.brightnessPct = backhaul::clampBrightnessPct(static_cast<double>(r.colour.brightnessPct) + static_cast<double>(backhaul::kColourStepPct) * steps);
  });
  edited(row);
}

void AppState::nudgeContrast(int row, int steps) {
  slots_.update(row, [steps](SlotRow& r) {
    r.colour.contrastPct = backhaul::clampContrastPct(static_cast<double>(r.colour.contrastPct) + static_cast<double>(backhaul::kColourStepPct) * steps);
  });
  edited(row);
}

void AppState::nudgeAutoTarget(int row, int steps) {
  slots_.update(row, [steps](SlotRow& r) { r.autoTargetDb = std::clamp(r.autoTargetDb + steps, kMinAutoTargetDb, kMaxAutoTargetDb); });
  edited(row);
}

void AppState::assignToSelected(int participantRow) { assignTo(selected_, participantRow); }

void AppState::assignTo(int slot, int participantRow) {
  const auto& people = participants_.rows();
  if (participantRow < 0 || participantRow >= people.size() || !slotActive(slot) || isShare(slots_.rows()[slot])) return;
  if (people[participantRow].isSelf || people[participantRow].slot == slot) return;
  const QString name = people[participantRow].name;
  const quint32 id = people[participantRow].id;
  // The person leaves the slot they were in: one person is never in two slots.
  const int previous = people[participantRow].slot;
  if (previous >= 0 && previous != slot) {
    slots_.update(previous, [](SlotRow& r) {
      r.zoomName.clear();
      r.userId = 0;
      r.situation.assigned = r.situation.connected = false;
      r.situation.videoOn = r.situation.audioOn = r.situation.hasLastFrame = false;
      r.width = r.height = r.fps = 0;
      r.level = 0.0;
    });
  }
  participants_.clearSlot(slot);
  participants_.setSlotOf(participantRow, slot);
  slots_.update(slot, [&name, id](SlotRow& r) {
    r.zoomName = name;
    r.userId = id;
    r.situation.assigned = true;
    // Until the first picture and sound arrive, treat the person as present but silent and dark.
    r.situation.connected = true;
    r.situation.videoOn = false;
    r.situation.audioOn = false;
    r.situation.hasLastFrame = false;
    r.width = r.height = r.fps = 0;
    r.level = 0.0;
  });
  emit changed();
  emit settingsEdited();  // the Zoom name of the slot is kept for next time
  emit assignmentsChanged();
}

QString AppState::audioDevice() const {
  if (audioDeviceName_.isEmpty()) return QString();
  return QStringLiteral("%1（%2）").arg(audioDeviceName_, audioAsio_ ? QStringLiteral("ASIO") : QStringLiteral("WASAPI"));
}

void AppState::setAudioAsio(bool asio) {
  if (audioAsio_ == asio) return;
  audioAsio_ = asio;
  emit changed();
  emit settingsEdited();
}

bool AppState::cropSlides() const {
  for (const SlotRow& r : slots_.rows()) {
    if (isShare(r)) return r.cropTo169;
  }
  return true;
}

void AppState::setCropSlides(bool crop) {
  bool any = false;
  for (int i = 0; i < slots_.rows().size(); ++i) {
    if (!isShare(slots_.rows()[i]) || slots_.rows()[i].cropTo169 == crop) continue;
    slots_.update(i, [crop](SlotRow& r) { r.cropTo169 = crop; });
    any = true;
  }
  if (!any) return;
  emit changed();
  emit settingsEdited();
}

bool AppState::shareCursor() const {
  for (const SlotRow& r : slots_.rows()) {
    if (isShare(r)) return r.cursorArrow;
  }
  return false;
}

void AppState::setShareCursor(bool on) {
  if (locked_) return;  // no arrow coming or going by a slip of the hand during the show
  bool any = false;
  for (int i = 0; i < slots_.rows().size(); ++i) {
    if (!isShare(slots_.rows()[i]) || slots_.rows()[i].cursorArrow == on) continue;
    slots_.update(i, [on](SlotRow& r) { r.cursorArrow = on; });
    any = true;
  }
  if (!any) return;
  emit changed();
  emit settingsEdited();
}

void AppState::setStandbyText(const QString& text) {
  const QString value = text.left(kMaxStandbyLength);
  if (value == standbyText_) return;
  standbyText_ = value;
  emit changed();
  emit settingsEdited();
}

void AppState::setPluginSettings(const QJsonObject& plugins) {
  if (plugins == pluginSettings_) return;
  pluginSettings_ = plugins;
  emit settingsEdited();
}

bool AppState::canAddSlot() const {
  return static_cast<int>(slots_.rows().size()) - slots_.shareCount() < kMaxPersonSlots;
}

void AppState::toggleRoute(int row, int channel) {
  if (channel < 1 || channel > audioChannels_ || channel > kMaxChannels) return;
  const quint32 bit = quint32{1} << (channel - 1);
  if (slots_.update(row, [bit](SlotRow& r) { r.channels ^= bit; })) {
    if (allMixChannel_ > 0) emit changed();  // the all-mix's warning may have changed
    emit settingsEdited();
  }
}

QStringList AppState::channelNames() const {
  if (channelNames_.size() == kMaxChannels) return channelNames_;
  QStringList padded = channelNames_;
  while (padded.size() < kMaxChannels) padded.push_back(QString());
  return padded;
}

QString AppState::channelName(int channel) const {
  return channel >= 1 && channel <= channelNames_.size() ? channelNames_[channel - 1] : QString();
}

void AppState::setChannelName(int channel, const QString& name) {
  if (channel < 1 || channel > kMaxChannels) return;
  const QString value = cleanName(name);
  if (channelNames_.size() < kMaxChannels) channelNames_ = channelNames();
  if (channelNames_[channel - 1] == value) return;
  channelNames_[channel - 1] = value;
  emit changed();
  emit settingsEdited();
}

void AppState::setLabel(int row, const QString& text) {
  const QString value = text.left(kMaxLabelLength);
  if (row < 0 || row >= slots_.rows().size() || slots_.rows()[row].label == value) return;
  slots_.update(row, [&value](SlotRow& r) { r.label = value; });
  refreshDisplays();
  emit changed();
  emit settingsEdited();
}

void AppState::setZoomName(int row, const QString& text) {
  const QString value = text.left(kMaxZoomNameLength);
  if (row < 0 || row >= slots_.rows().size() || slots_.rows()[row].zoomName == value) return;
  slots_.update(row, [&value](SlotRow& r) { r.zoomName = value; });
  emit settingsEdited();
}

void AppState::moveSlot(int from, int to) {
  const int count = static_cast<int>(slots_.rows().size());
  if (from < 0 || from >= count || isShare(slots_.rows()[from])) return;
  // Only among the people: dropped below the last person, it goes to the end of the people.
  int lastPerson = 0;
  for (int i = 0; i < count; ++i) {
    if (!isShare(slots_.rows()[i])) lastPerson = i;
  }
  to = std::clamp(to, 0, lastPerson);
  if (!backhaul::isRealMove(from, to, count)) return;
  if (!slots_.moveRow(from, to)) return;
  // Person slots are numbered 1, 2, ... in the order they stand in.
  int number = 0;
  for (int i = 0; i < count; ++i) {
    if (isShare(slots_.rows()[i])) continue;
    const QString text = QString::number(++number);
    if (slots_.rows()[i].number != text) slots_.update(i, [&text](SlotRow& r) { r.number = text; });
  }
  participants_.slotMoved(from, to, count, slotNumbers());
  for (auto it = slotByScreen_.begin(); it != slotByScreen_.end(); ++it) {
    it.value() = backhaul::positionAfterMove(it.value(), from, to, count);
  }
  const int selected = backhaul::positionAfterMove(selected_, from, to, count);
  refreshDisplays();
  if (selected != selected_) {
    selected_ = selected;
    emit selectedChanged();
  }
  emit slotMoved(from, to);
  emit changed();
  emit settingsEdited();
}

QStringList AppState::slotNumbers() const {
  QStringList numbers;
  for (const SlotRow& r : slots_.rows()) numbers.push_back(r.number);
  return numbers;
}

void AppState::addPersonSlot() {
  if (!canAddSlot()) return;
  const auto& rows = slots_.rows();
  int at = 0;  // new people go right after the last person, before the slides
  for (int i = 0; i < rows.size(); ++i) {
    if (!isShare(rows[i])) at = i + 1;
  }
  const int number = static_cast<int>(rows.size()) - slots_.shareCount() + 1;
  SlotRow row;
  row.number = QString::number(number);
  row.label = T("演者%1").arg(number);
  row.situation.kind = backhaul::SlotKind::Person;
  slots_.insertRow(at, row);
  participants_.slotInserted(at, slotNumbers());
  for (auto it = slotByScreen_.begin(); it != slotByScreen_.end(); ++it) {
    if (it.value() >= at) ++it.value();
  }
  refreshDisplays();
  if (selected_ >= at) ++selected_;
  setSelected(at);
  emit selectedChanged();
  emit changed();
  emit settingsEdited();
}

QJsonObject AppState::settingsJson() const {
  QJsonArray slotArray;
  for (const SlotRow& r : slots_.rows()) {
    const QJsonArray channels = channelsJson(r.channels);
    QJsonObject slot;
    slot[QStringLiteral("kind")] = isShare(r) ? QStringLiteral("share") : QStringLiteral("person");
    slot[QStringLiteral("label")] = r.label;
    // A slide slot has no person set up for it; what it shows there is who shares right now.
    slot[QStringLiteral("zoomName")] = isShare(r) ? QString() : r.zoomName;
    slot[QStringLiteral("freezeOnLoss")] = r.situation.onDisconnect == backhaul::DisconnectPolicy::Freeze;
    // Only written when used, so a file of a slot that never had an image stays as it was.
    if (!r.lossImage.isEmpty()) slot[QStringLiteral("lossImage")] = r.lossImage;
    if (r.situation.onDisconnect == backhaul::DisconnectPolicy::Image) slot[QStringLiteral("onLoss")] = QStringLiteral("image");
    slot[QStringLiteral("gainDb")] = r.gainDb;
    slot[QStringLiteral("delayMs")] = r.delayMs;
    if (r.held) slot[QStringLiteral("held")] = true;
    if (r.videoDelayMs != 0) slot[QStringLiteral("videoDelayMs")] = r.videoDelayMs;  // only when used, like the colour
    // Only written when turned, so a file of a slot left as it comes stays as it was.
    if (r.rotation != backhaul::Rotation::None)
      slot[QStringLiteral("rotation")] = r.rotation == backhaul::Rotation::Right90 ? QStringLiteral("right") : QStringLiteral("left");
    // Only written when switched on or moved, so a file without them stays as it was.
    if (r.autoLevel) slot[QStringLiteral("autoLevel")] = true;
    if (r.autoTargetDb != kDefaultAutoTargetDb) slot[QStringLiteral("autoTargetDb")] = r.autoTargetDb;
    // Only written when moved from the standard, so a file without them stays as it was.
    if (r.colour.brightnessPct != 0) slot[QStringLiteral("brightnessPct")] = r.colour.brightnessPct;
    if (r.colour.contrastPct != backhaul::kDefaultContrastPct) slot[QStringLiteral("contrastPct")] = r.colour.contrastPct;
    slot[QStringLiteral("channels")] = channels;
    if (isShare(r)) slot[QStringLiteral("cropTo169")] = r.cropTo169;
    if (r.cursorArrow) slot[QStringLiteral("cursorArrow")] = true;  // only when on: older files read as off
    slotArray.push_back(slot);
  }
  QJsonObject audio;
  audio[QStringLiteral("method")] = audioAsio_ ? QStringLiteral("asio") : QStringLiteral("wasapi");
  audio[QStringLiteral("device")] = audioDeviceName_;
  audio[QStringLiteral("input")] = micDeviceName_;
  if (!spareDeviceName_.isEmpty()) audio[QStringLiteral("spare")] = spareDeviceName_;
  audio[QStringLiteral("sendQuality")] =
      sendQuality_ == 2 ? QStringLiteral("music") : sendQuality_ == 1 ? QStringLiteral("original") : QStringLiteral("speech");
  audio[QStringLiteral("sendStereo")] = sendStereo_;
  audio[QStringLiteral("limit")] = limitOutputs_;
  if (allMixChannel_ > 0) audio[QStringLiteral("allMix")] = allMixChannel_;
  const QJsonArray names = namesJson(channelNames_);
  if (!names.isEmpty()) audio[QStringLiteral("channelNames")] = names;
  QJsonArray profiles;  // the other devices used before; the current one is written above and in the slots
  for (const auto& e : profiles_.entries()) {
    const QString device = QString::fromStdString(e.device);
    if (device == audioDeviceName_) continue;
    QJsonObject p;
    p[QStringLiteral("device")] = device;
    QStringList profileNames;
    for (const std::string& n : e.profile.names) profileNames.push_back(QString::fromStdString(n));
    p[QStringLiteral("channelNames")] = namesJson(profileNames);
    QJsonArray routes;
    for (const std::uint32_t mask : e.profile.routes) routes.push_back(channelsJson(mask));
    p[QStringLiteral("routes")] = routes;
    profiles.push_back(p);
  }
  if (!profiles.isEmpty()) audio[QStringLiteral("profiles")] = profiles;
  if (!recordFolder_.isEmpty()) audio[QStringLiteral("recordFolder")] = recordFolder_;

  QJsonObject root;
  root[QStringLiteral("format")] = 1;
  root[QStringLiteral("audio")] = audio;
  root[QStringLiteral("slots")] = slotArray;
  QJsonArray outputs;
  for (auto it = slotByScreen_.constBegin(); it != slotByScreen_.constEnd(); ++it) {
    QJsonObject o;
    o[QStringLiteral("screen")] = it.key();
    o[QStringLiteral("slot")] = it.value();
    outputs.push_back(o);
  }
  root[QStringLiteral("outputs")] = outputs;
  root[QStringLiteral("gridScreen")] = gridScreen_;
  if (venueRate_ != backhaul::VenueRate::Any) root[QStringLiteral("venueRate")] = QString::fromLatin1(backhaul::venueRateKey(venueRate_));
  QJsonObject zoom;
  zoom[QStringLiteral("meetingId")] = meetingId_;
  zoom[QStringLiteral("name")] = joinName_;
  zoom[QStringLiteral("size")] = qualityAuto_ ? QStringLiteral("auto") : QStringLiteral("720");
  if (!rejoins_) zoom[QStringLiteral("rejoin")] = false;
  root[QStringLiteral("zoom")] = zoom;
  QJsonObject returning;
  returning[QStringLiteral("device")] = videoDeviceName_;
  returning[QStringLiteral("as")] = returnAsShare_ ? QStringLiteral("share") : QStringLiteral("camera");
  if (returnInAll_) returning[QStringLiteral("inAll")] = true;
  root[QStringLiteral("return")] = returning;
  root[QStringLiteral("standbyText")] = standbyText_;
  if (!pluginSettings_.isEmpty()) root[QStringLiteral("plugins")] = pluginSettings_;
  root[QStringLiteral("language")] = language_;
  if (!checksUpdates_) root[QStringLiteral("checksUpdates")] = false;
  if (tellsArrivals_) root[QStringLiteral("tellsArrivals")] = true;
  if (oscPort_ != kDefaultOscPort || !oscAllow_.isEmpty()) {
    QJsonObject osc;
    osc[QStringLiteral("port")] = oscPort_;
    osc[QStringLiteral("allow")] = oscAllow_;
    root[QStringLiteral("osc")] = osc;
  }
  if (textSize_ != backhaul::TextSize::Standard || highContrast_ || touchMode_) {
    QJsonObject look;
    look[QStringLiteral("textSize")] = textSize();
    if (highContrast_) look[QStringLiteral("highContrast")] = true;
    if (touchMode_) look[QStringLiteral("touch")] = true;
    root[QStringLiteral("look")] = look;
  }
  root[QStringLiteral("role")] = role();
  root[QStringLiteral("roleScreen")] = roleScreen_;
  QJsonObject twoShot;
  twoShot[QStringLiteral("fill")] = twoShotFill_;
  twoShot[QStringLiteral("solo")] = twoShotSolo_;
  twoShot[QStringLiteral("swapped")] = twoShotSwapped_;
  root[QStringLiteral("twoShot")] = twoShot;
  return root;
}

bool AppState::applySettings(const QJsonObject& settings) {
  if (settings.value(QStringLiteral("format")).toInt() != 1) return false;
  const QJsonValue slotsValue = settings.value(QStringLiteral("slots"));
  const QJsonValue audioValue = settings.value(QStringLiteral("audio"));
  if (!slotsValue.isArray() || !audioValue.isObject()) return false;
  const QJsonObject audio = audioValue.toObject();
  const QString method = audio.value(QStringLiteral("method")).toString();
  if (method != QStringLiteral("asio") && method != QStringLiteral("wasapi")) return false;
  if (!audio.value(QStringLiteral("device")).isString()) return false;

  // The spare output device: absent in files written before there was one, and when none is chosen.
  QString spareDevice;
  const QJsonValue spareValue = audio.value(QStringLiteral("spare"));
  if (!spareValue.isUndefined()) {
    if (!spareValue.isString()) return false;
    spareDevice = spareValue.toString().left(kMaxZoomNameLength);
  }
  // The protection of the outputs: absent in files written before it existed (then on).
  bool limit = true;
  const QJsonValue limitValue = audio.value(QStringLiteral("limit"));
  if (!limitValue.isUndefined()) {
    if (!limitValue.isBool()) return false;
    limit = limitValue.toBool();
  }
  // The all-mix channel: absent in files written before it existed, and when it is not sent (then 0).
  int allMix = 0;
  const QJsonValue allMixValue = audio.value(QStringLiteral("allMix"));
  if (!allMixValue.isUndefined()) {
    const int n = allMixValue.toInt(-1);
    if (!allMixValue.isDouble() || n < 1 || n > kMaxChannels || static_cast<double>(n) != allMixValue.toDouble()) return false;
    allMix = n;
  }
  // Names of the output channels and what other devices had: absent in files written before there were any.
  QStringList channelNames;
  for (int i = 0; i < kMaxChannels; ++i) channelNames.push_back(QString());
  const QJsonValue namesValue = audio.value(QStringLiteral("channelNames"));
  if (!namesValue.isUndefined() && !parseNames(namesValue, &channelNames)) return false;
  backhaul::ChannelProfileBook profiles;
  const QJsonValue profilesValue = audio.value(QStringLiteral("profiles"));
  if (!profilesValue.isUndefined()) {
    if (!profilesValue.isArray() || profilesValue.toArray().size() > static_cast<int>(backhaul::kMaxChannelProfiles)) return false;
    for (const QJsonValue& v : profilesValue.toArray()) {
      const QJsonObject o = v.toObject();
      const QJsonValue routesValue = o.value(QStringLiteral("routes"));
      QStringList names;
      if (!v.isObject() || !o.value(QStringLiteral("device")).isString() || o.value(QStringLiteral("device")).toString().isEmpty() ||
          !parseNames(o.value(QStringLiteral("channelNames")), &names) || !routesValue.isArray() ||
          routesValue.toArray().size() > kMaxProfileRows) {
        return false;
      }
      backhaul::ChannelProfile profile;
      for (const QString& n : names) profile.names.push_back(n.toStdString());
      for (const QJsonValue& r : routesValue.toArray()) {
        quint32 mask = 0;
        if (!parseChannelMask(r, &mask)) return false;
        profile.routes.push_back(mask);
      }
      profiles.store(o.value(QStringLiteral("device")).toString().left(kMaxZoomNameLength).toStdString(), std::move(profile));
    }
  }
  // Where recordings go: absent in files written before recording existed (then not chosen).
  QString recordFolder;
  const QJsonValue recordValue = audio.value(QStringLiteral("recordFolder"));
  if (!recordValue.isUndefined()) {
    if (!recordValue.isString()) return false;
    recordFolder = recordValue.toString().left(kMaxPathLength);
  }
  // Sending side: absent in files written before the sound role existed.
  QString micDevice;
  int sendQuality = 0;
  bool sendStereo = false;
  if (audio.contains(QStringLiteral("input"))) {
    const QString quality = audio.value(QStringLiteral("sendQuality")).toString();
    if (!audio.value(QStringLiteral("input")).isString() || !audio.value(QStringLiteral("sendStereo")).isBool() ||
        (quality != QStringLiteral("speech") && quality != QStringLiteral("original") && quality != QStringLiteral("music"))) {
      return false;
    }
    micDevice = audio.value(QStringLiteral("input")).toString().left(kMaxZoomNameLength);
    sendQuality = quality == QStringLiteral("music") ? 2 : quality == QStringLiteral("original") ? 1 : 0;
    sendStereo = audio.value(QStringLiteral("sendStereo")).toBool();
  }

  QVector<SlotRow> people;
  QVector<SlotRow> shares;
  const QJsonArray slotArray = slotsValue.toArray();
  for (const QJsonValue& value : slotArray) {
    if (!value.isObject()) return false;
    const QJsonObject slot = value.toObject();
    const QString kind = slot.value(QStringLiteral("kind")).toString();
    if (kind != QStringLiteral("person") && kind != QStringLiteral("share")) return false;
    const QJsonValue gain = slot.value(QStringLiteral("gainDb"));
    const QJsonValue delay = slot.value(QStringLiteral("delayMs"));
    const QJsonValue channels = slot.value(QStringLiteral("channels"));
    if (!slot.value(QStringLiteral("label")).isString() || !slot.value(QStringLiteral("zoomName")).isString() ||
        !slot.value(QStringLiteral("freezeOnLoss")).isBool() || !gain.isDouble() || !delay.isDouble() ||
        !channels.isArray()) {
      return false;
    }
    SlotRow r;
    r.situation.kind = kind == QStringLiteral("share") ? backhaul::SlotKind::Share : backhaul::SlotKind::Person;
    r.label = slot.value(QStringLiteral("label")).toString().left(kMaxLabelLength);
    r.zoomName = slot.value(QStringLiteral("zoomName")).toString().left(kMaxZoomNameLength);
    r.situation.onDisconnect = slot.value(QStringLiteral("freezeOnLoss")).toBool()
                                   ? backhaul::DisconnectPolicy::Freeze
                                   : backhaul::DisconnectPolicy::NameCard;
    const QJsonValue lossImage = slot.value(QStringLiteral("lossImage"));  // absent in older files and when none was chosen
    if (!lossImage.isUndefined() && (!lossImage.isString() || lossImage.toString().size() > kMaxImagePathLength)) return false;
    r.lossImage = lossImage.toString();
    const QJsonValue onLoss = slot.value(QStringLiteral("onLoss"));  // absent unless the image is what shows
    if (!onLoss.isUndefined()) {
      if (!onLoss.isString() || onLoss.toString() != QStringLiteral("image")) return false;
      if (r.lossImage.isEmpty() || r.situation.kind == backhaul::SlotKind::Share) return false;
      r.situation.onDisconnect = backhaul::DisconnectPolicy::Image;
    }
    lookAtLossImage(r);
    const double gainDb = gain.toDouble();
    const double delayMs = delay.toDouble();
    if (!(gainDb >= kMinGainDb && gainDb <= kMaxGainDb) || !(delayMs >= 0.0 && delayMs <= kMaxDelayMs)) return false;
    r.gainDb = std::round(gainDb * 2.0) / 2.0;
    r.delayMs = static_cast<int>(std::lround(delayMs));
    const QJsonValue held = slot.value(QStringLiteral("held"));  // absent in older files and when not held
    if (!held.isUndefined() && !held.isBool()) return false;
    r.held = held.toBool(false);
    const QJsonValue rotation = slot.value(QStringLiteral("rotation"));  // absent in older files and when not turned
    if (!rotation.isUndefined()) {
      if (!rotation.isString()) return false;
      if (rotation.toString() == QStringLiteral("right")) r.rotation = backhaul::Rotation::Right90;
      else if (rotation.toString() == QStringLiteral("left")) r.rotation = backhaul::Rotation::Left90;
      else return false;
    }
    const QJsonValue autoLevel = slot.value(QStringLiteral("autoLevel"));  // absent in older files and when off
    if (!autoLevel.isUndefined() && !autoLevel.isBool()) return false;
    r.autoLevel = autoLevel.toBool(false);
    const QJsonValue autoTarget = slot.value(QStringLiteral("autoTargetDb"));  // absent in older files and when -20
    if (!autoTarget.isUndefined()) {
      const double t = autoTarget.toDouble(0.0);
      if (!autoTarget.isDouble() || !(t >= kMinAutoTargetDb && t <= kMaxAutoTargetDb)) return false;
      r.autoTargetDb = static_cast<int>(std::lround(t));
    }
    const QJsonValue videoDelay = slot.value(QStringLiteral("videoDelayMs"));  // absent in older files and when none
    if (!videoDelay.isUndefined()) {
      const double v = videoDelay.toDouble(0.0);
      if (!videoDelay.isDouble() || !(v >= 0.0 && v <= backhaul::kMaxVideoDelayMs) || r.situation.kind == backhaul::SlotKind::Share) return false;
      r.videoDelayMs = backhaul::clampVideoDelayMs(std::lround(v));
    }
    const QJsonValue brightness = slot.value(QStringLiteral("brightnessPct"));  // absent in older files and when standard
    if (!brightness.isUndefined()) {
      const double b = brightness.toDouble(0.0);
      if (!brightness.isDouble() || !(b >= backhaul::kMinBrightnessPct && b <= backhaul::kMaxBrightnessPct)) return false;
      r.colour.brightnessPct = backhaul::clampBrightnessPct(b);
    }
    const QJsonValue contrast = slot.value(QStringLiteral("contrastPct"));
    if (!contrast.isUndefined()) {
      const double c = contrast.toDouble(0.0);
      if (!contrast.isDouble() || !(c >= backhaul::kMinContrastPct && c <= backhaul::kMaxContrastPct)) return false;
      r.colour.contrastPct = backhaul::clampContrastPct(c);
    }
    const QJsonArray channelArray = channels.toArray();
    for (const QJsonValue& ch : channelArray) {
      const int n = ch.toInt(0);
      if (!ch.isDouble() || n < 1 || n > kMaxChannels) return false;
      r.channels |= quint32{1} << (n - 1);
    }
    const QJsonValue arrow = slot.value(QStringLiteral("cursorArrow"));  // absent in older files and when off
    if (!arrow.isUndefined()) {
      if (!arrow.isBool() || !isShare(r)) return false;
      r.cursorArrow = arrow.toBool();
    }
    if (isShare(r)) {
      const QJsonValue crop = slot.value(QStringLiteral("cropTo169"));
      if (!crop.isBool()) return false;
      r.cropTo169 = crop.toBool();
      r.zoomName.clear();  // older files may hold the name of whoever shared last
      shares.push_back(r);
    } else {
      people.push_back(r);
    }
  }
  if (people.isEmpty() || people.size() > kMaxPersonSlots || shares.size() > kMaxShareSlots) return false;

  // Monitor assignments: absent in files written before the video output page existed.
  QMap<QString, int> slotByScreen;
  const QJsonValue outputsValue = settings.value(QStringLiteral("outputs"));
  if (!outputsValue.isUndefined()) {
    if (!outputsValue.isArray()) return false;
    const QJsonArray outputs = outputsValue.toArray();
    if (outputs.size() > kMaxRememberedScreens) return false;
    for (const QJsonValue& value : outputs) {
      const QJsonObject o = value.toObject();
      const QJsonValue screen = o.value(QStringLiteral("screen"));
      const QJsonValue slot = o.value(QStringLiteral("slot"));
      const int row = slot.toInt(-1);
      if (!screen.isString() || screen.toString().isEmpty() || !slot.isDouble() || row < 0 ||
          row >= people.size() + shares.size()) {
        return false;
      }
      slotByScreen.insert(screen.toString().left(kMaxZoomNameLength), row);
    }
  }
  const QJsonValue gridValue = settings.value(QStringLiteral("gridScreen"));
  if (!gridValue.isUndefined() && !gridValue.isString()) return false;
  // The venue's frame rate: absent in older files and when not chosen.
  backhaul::VenueRate venueRate = backhaul::VenueRate::Any;
  const QJsonValue venueValue = settings.value(QStringLiteral("venueRate"));
  if (!venueValue.isUndefined()) {
    if (!venueValue.isString() || !backhaul::venueRateFromKey(venueValue.toString().toStdString(), &venueRate)) return false;
  }
  // Zoom page: absent in older files.
  QString meetingId = meetingId_, joinName = joinName_;
  bool qualityAuto = qualityAuto_;
  bool rejoins = true;  // absent in files written before this PC could come back by itself
  const QJsonValue zoomValue = settings.value(QStringLiteral("zoom"));
  if (!zoomValue.isUndefined()) {
    const QJsonObject zoom = zoomValue.toObject();
    const QString size = zoom.value(QStringLiteral("size")).toString();
    if (!zoomValue.isObject() || !zoom.value(QStringLiteral("meetingId")).isString() ||
        !zoom.value(QStringLiteral("name")).isString() ||
        (size != QStringLiteral("auto") && size != QStringLiteral("720"))) {
      return false;
    }
    meetingId = zoom.value(QStringLiteral("meetingId")).toString().left(kMaxLabelLength);
    joinName = zoom.value(QStringLiteral("name")).toString().left(kMaxLabelLength);
    qualityAuto = size == QStringLiteral("auto");
    const QJsonValue rejoinValue = zoom.value(QStringLiteral("rejoin"));
    if (!rejoinValue.isUndefined()) {
      if (!rejoinValue.isBool()) return false;
      rejoins = rejoinValue.toBool();
    }
  }

  // Role: absent in files written before roles existed (those PCs did everything).
  backhaul::Role role = backhaul::Role::All;
  QString roleScreen;
  bool fill = true, solo = false, swapped = false;
  const QJsonValue roleValue = settings.value(QStringLiteral("role"));
  if (!roleValue.isUndefined()) {
    const QJsonValue screen = settings.value(QStringLiteral("roleScreen"));
    const QJsonValue twoShotValue = settings.value(QStringLiteral("twoShot"));
    const QJsonObject twoShot = twoShotValue.toObject();
    if (!roleValue.isString() || !backhaul::roleFromKey(roleValue.toString().toStdString(), &role) ||
        !screen.isString() || !twoShotValue.isObject() || !twoShot.value(QStringLiteral("fill")).isBool() ||
        !twoShot.value(QStringLiteral("solo")).isBool() || !twoShot.value(QStringLiteral("swapped")).isBool()) {
      return false;
    }
    roleScreen = screen.toString().left(kMaxZoomNameLength);
    fill = twoShot.value(QStringLiteral("fill")).toBool();
    solo = twoShot.value(QStringLiteral("solo")).toBool();
    swapped = twoShot.value(QStringLiteral("swapped")).toBool();
  }
  if (role == backhaul::Role::TwoShot && people.size() < 2) return false;

  // Standby text of the slide output: absent in older files, which then get the usual word.
  QString standbyText = QStringLiteral("SLIDE");
  const QJsonValue standbyValue = settings.value(QStringLiteral("standbyText"));
  if (!standbyValue.isUndefined()) {
    if (!standbyValue.isString()) return false;
    standbyText = standbyValue.toString().left(kMaxStandbyLength);
  }

  // Return picture: absent in files written before that role existed.
  QString videoDevice;
  // Language: absent in files written before there was a choice; those PCs keep what they show now.
  QString language = language_;
  const QJsonValue languageValue = settings.value(QStringLiteral("language"));
  if (!languageValue.isUndefined()) {
    language = languageValue.toString();
    if (language != QStringLiteral("en") && language != QStringLiteral("ja")) return false;
  }
  // Looking for updates: absent in files written before there was an updater, and then on.
  bool checksUpdates = true;
  const QJsonValue checksValue = settings.value(QStringLiteral("checksUpdates"));
  if (!checksValue.isUndefined()) {
    if (!checksValue.isBool()) return false;
    checksUpdates = checksValue.toBool();
  }
  // The notice when someone comes into a slot: absent in older files and when off.
  bool tellsArrivals = false;
  const QJsonValue arrivalsValue = settings.value(QStringLiteral("tellsArrivals"));
  if (!arrivalsValue.isUndefined()) {
    if (!arrivalsValue.isBool()) return false;
    tellsArrivals = arrivalsValue.toBool();
  }
  // Remote control by OSC: absent in files written before it existed.
  int oscPort = kDefaultOscPort;
  QString oscAllow;
  const QJsonValue oscValue = settings.value(QStringLiteral("osc"));
  if (!oscValue.isUndefined()) {
    if (!oscValue.isObject()) return false;
    const QJsonObject osc = oscValue.toObject();
    const int port = osc.value(QStringLiteral("port")).toInt(-1);
    if (port < 1024 || port > 65535 || !osc.value(QStringLiteral("allow")).isString()) return false;
    oscPort = port;
    oscAllow = osc.value(QStringLiteral("allow")).toString().left(kMaxOscAllowLength);
  }
  // How the screen looks: absent in files written before there was a choice, and then standard.
  backhaul::TextSize textSize = backhaul::TextSize::Standard;
  bool highContrast = false;
  bool touchMode = false;
  const QJsonValue lookValue = settings.value(QStringLiteral("look"));
  if (!lookValue.isUndefined()) {
    if (!lookValue.isObject()) return false;
    const QJsonObject look = lookValue.toObject();
    const QJsonValue sizeValue = look.value(QStringLiteral("textSize"));
    if (!sizeValue.isUndefined() && !(sizeValue.isString() && backhaul::parseTextSize(sizeValue.toString().toStdString(), &textSize))) {
      return false;
    }
    const QJsonValue contrastValue = look.value(QStringLiteral("highContrast"));
    const QJsonValue touchValue = look.value(QStringLiteral("touch"));
    if ((!contrastValue.isUndefined() && !contrastValue.isBool()) || (!touchValue.isUndefined() && !touchValue.isBool())) return false;
    highContrast = contrastValue.toBool();
    touchMode = touchValue.toBool();
  }
  bool returnAsShare = false;
  bool returnInAll = false;
  const QJsonValue returnValue = settings.value(QStringLiteral("return"));
  if (!returnValue.isUndefined()) {
    const QJsonObject returning = returnValue.toObject();
    const QString as = returning.value(QStringLiteral("as")).toString();
    if (!returnValue.isObject() || !returning.value(QStringLiteral("device")).isString() ||
        (as != QStringLiteral("camera") && as != QStringLiteral("share"))) {
      return false;
    }
    videoDevice = returning.value(QStringLiteral("device")).toString().left(kMaxZoomNameLength);
    returnAsShare = as == QStringLiteral("share");
    // Absent in files written before the all-in-one PC could send the return.
    const QJsonValue inAll = returning.value(QStringLiteral("inAll"));
    if (!inAll.isUndefined() && !inAll.isBool()) return false;
    returnInAll = inAll.toBool();
  }

  // Plug-ins: absent in older files. What is inside is checked by the plug-in part itself.
  const QJsonValue pluginsValue = settings.value(QStringLiteral("plugins"));
  if (!pluginsValue.isUndefined() && !pluginsValue.isObject()) return false;

  // People first, then slides, numbered in order.
  QVector<SlotRow> rows;
  for (int i = 0; i < people.size(); ++i) {
    people[i].number = QString::number(i + 1);
    rows.push_back(people[i]);
  }
  for (int i = 0; i < shares.size(); ++i) {
    shares[i].number = i == 0 ? QStringLiteral("S") : QStringLiteral("S%1").arg(i + 1);
    rows.push_back(shares[i]);
  }
  slots_.setRows(rows);
  participants_.setRows({}, slotNumbers());
  slotByScreen_ = slotByScreen;
  pluginSettings_ = pluginsValue.toObject();
  gridScreen_ = gridValue.toString().left(kMaxZoomNameLength);
  venueRate_ = venueRate;
  meetingId_ = meetingId;
  joinName_ = joinName;
  qualityAuto_ = qualityAuto;
  standbyText_ = standbyText;
  videoDeviceName_ = videoDevice;
  returnAsShare_ = returnAsShare;
  returnInAll_ = returnInAll;
  checksUpdates_ = checksUpdates;
  tellsArrivals_ = tellsArrivals;
  oscPort_ = oscPort;
  oscAllow_ = oscAllow;
  textSize_ = textSize;
  highContrast_ = highContrast;
  touchMode_ = touchMode;
  rejoins_ = rejoins;
  if (language != language_) {
    language_ = language;
    emit languageChanged();
  }
  role_ = role;
  roleScreen_ = roleScreen;
  twoShotFill_ = fill;
  twoShotSolo_ = solo;
  twoShotSwapped_ = swapped;
  refreshDisplays();
  refreshTwoShotSplit();
  emit roleChanged();
  audioAsio_ = method == QStringLiteral("asio");
  audioDeviceName_ = audio.value(QStringLiteral("device")).toString().left(kMaxZoomNameLength);
  spareDeviceName_ = spareDevice == audioDeviceName_ ? QString() : spareDevice;  // a device is not its own spare
  micDeviceName_ = micDevice;
  sendQuality_ = sendQuality;
  sendStereo_ = sendStereo;
  limitOutputs_ = limit;
  allMixChannel_ = allMix;
  channelNames_ = channelNames;
  profiles_ = profiles;
  recordFolder_ = recordFolder;
  selected_ = 0;
  emit selectedChanged();
  emit changed();
  return true;
}

void AppState::loadDefaults() {
  QVector<SlotRow> rows;
  for (int i = 1; i <= 4; ++i) {
    SlotRow r;
    r.number = QString::number(i);
    r.label = T("演者%1").arg(i);
    r.situation.kind = backhaul::SlotKind::Person;
    r.channels = quint32{1} << (i - 1);
    rows.push_back(r);
  }
  SlotRow slide;
  slide.number = QStringLiteral("S");
  slide.label = T("スライド");
  slide.situation.kind = backhaul::SlotKind::Share;
  slide.cropTo169 = true;
  slide.channels = quint32{1} << 4;
  rows.push_back(slide);
  slots_.setRows(rows);
  participants_.setRows({}, slotNumbers());
  slotByScreen_.clear();
  gridScreen_.clear();
  venueRate_ = backhaul::VenueRate::Any;
  standbyText_ = QStringLiteral("SLIDE");
  pluginSettings_ = QJsonObject();
  videoDeviceName_.clear();
  returnAsShare_ = false;
  returnInAll_ = false;
  oscPort_ = kDefaultOscPort;
  oscAllow_.clear();
  role_ = backhaul::Role::Unset;
  roleScreen_.clear();
  twoShotFill_ = true;
  twoShotSolo_ = twoShotSwapped_ = false;
  refreshDisplays();
  refreshTwoShotSplit();
  emit roleChanged();
  audioAsio_ = false;
  audioDeviceName_.clear();
  micDeviceName_.clear();
  sendQuality_ = 0;
  sendStereo_ = false;
  limitOutputs_ = true;
  allMixChannel_ = 0;
  channelNames_.clear();
  for (int i = 0; i < kMaxChannels; ++i) channelNames_.push_back(QString());
  profiles_.clear();
  recordFolder_.clear();
  selected_ = 0;
  emit selectedChanged();
  emit changed();
}

void AppState::setScreens(const QVector<ScreenInfo>& screens, const QString& operatorKey) {
  screens_ = screens;
  operatorKey_ = operatorKey;
  refreshDisplays();
  emit changed();
}

QVector<int> AppState::outputRows() const {
  QVector<int> rows;
  for (int i = 0; i < screens_.size(); ++i) {
    if (screens_[i].key != operatorKey_) rows.push_back(i);
  }
  return rows;
}

void AppState::refreshDisplays() {
  const auto& slotRows = slots_.rows();
  QVector<DisplayRow> rows;
  QVector<QStringList> shownOn(slotRows.size());
  for (const ScreenInfo& s : screens_) {
    DisplayRow r;
    r.key = s.key;
    r.title = s.title;
    r.mode = s.mode;
    r.isOperator = s.key == operatorKey_;
    // Single-output roles send their one picture to one monitor; the slot-by-monitor
    // table belongs to the "everything" role and is left alone meanwhile.
    const bool single = backhaul::singleOutput(role_);
    // A PC whose role shows no pictures (sound, return) opens no output window at all,
    // whatever monitors were set up for another role.
    const bool pictures = backhaul::receivesVideo(role_) || role_ == backhaul::Role::Unset;
    const int slot = !pictures ? -1
                     : single  ? (s.key == roleScreen_ && roleRow() >= 0 && roleRow() < slotRows.size() ? roleRow() : -1)
                               : slotByScreen_.value(s.key, -1);
    if (r.isOperator) {
      r.slotText = T("操作画面（このPCの画面）");
    } else if (slot >= 0 && slot < slotRows.size()) {
      r.slot = slot;
      const bool share = slotRows[slot].situation.kind == backhaul::SlotKind::Share;
      r.slotText = QStringLiteral("%1%2　%3").arg(share ? QString() : T("枠"), slotRows[slot].number, slotRows[slot].label);
      shownOn[slot].push_back(s.title);
    } else {
      r.slotText = T("出さない（黒）");
    }
    // Checked against the venue's rate: the monitors that show something, the 2×2 grid's
    // monitor included (it may show the grid at any time).
    const bool used = !r.isOperator && (r.slot >= 0 || (pictures && !single && !gridScreen_.isEmpty() && s.key == gridScreen_));
    if (venueRate_ != backhaul::VenueRate::Any && !r.isOperator) {
      switch (backhaul::compareRate(venueRate_, s.rate, used)) {
        case backhaul::RateMatch::NotChecked: r.rateState = QStringLiteral("unused"); break;
        case backhaul::RateMatch::Same: r.rateState = QStringLiteral("same"); break;
        case backhaul::RateMatch::Differs: r.rateState = QStringLiteral("differs"); break;
        case backhaul::RateMatch::Unknown: r.rateState = QStringLiteral("unknown"); break;
      }
      r.rateRough = used && backhaul::known(s.rate) && !s.rate.exact;
    }
    rows.push_back(r);
  }
  displays_.setRows(rows);
  for (int i = 0; i < slotRows.size(); ++i) {
    const QString text = shownOn[i].join(QStringLiteral("、"));
    if (slotRows[i].display != text) slots_.update(i, [&text](SlotRow& r) { r.display = text; });
  }
}

QStringList AppState::outputChoices() const {
  QStringList choices{T("出さない（黒）")};
  for (const SlotRow& r : slots_.rows()) {
    const bool share = r.situation.kind == backhaul::SlotKind::Share;
    choices.push_back(QStringLiteral("%1%2　%3").arg(share ? QString() : T("枠"), r.number, r.label));
  }
  return choices;
}

void AppState::setDisplayChoice(int displayRow, int choice) {
  if (displayRow < 0 || displayRow >= screens_.size() || choice < 0 || choice > slots_.rows().size()) return;
  const QString key = screens_[displayRow].key;
  if (key == operatorKey_) return;
  const int slot = choice - 1;
  if (slotByScreen_.value(key, -1) == slot) return;
  if (slot < 0) {
    slotByScreen_.remove(key);
  } else {
    slotByScreen_.insert(key, slot);
  }
  refreshDisplays();
  emit changed();
  emit settingsEdited();
}

QStringList AppState::gridChoices() const {
  QStringList choices{T("出さない")};
  for (const int row : outputRows()) choices.push_back(screens_[row].title);
  return choices;
}

int AppState::gridChoice() const {
  const QVector<int> rows = outputRows();
  for (int i = 0; i < rows.size(); ++i) {
    if (screens_[rows[i]].key == gridScreen_) return i + 1;
  }
  return 0;
}

void AppState::setGridChoice(int choice) {
  const QVector<int> rows = outputRows();
  if (choice < 0 || choice > rows.size()) return;
  const QString key = choice == 0 ? QString() : screens_[rows[choice - 1]].key;
  if (key == gridScreen_) return;
  gridScreen_ = key;
  refreshDisplays();  // the grid's monitor is checked against the venue's rate
  emit changed();
  emit settingsEdited();
}

void AppState::setVenueRateChoice(int choice) {
  if (locked_ || choice < 0 || choice > 3) return;
  const auto rate = static_cast<backhaul::VenueRate>(choice);
  if (rate == venueRate_) return;
  venueRate_ = rate;
  refreshDisplays();
  emit changed();
  emit settingsEdited();
}

QString AppState::venueRateText() const {
  switch (venueRate_) {
    case backhaul::VenueRate::Any: return QString();
    case backhaul::VenueRate::Hz5994: return QStringLiteral("59.94");
    case backhaul::VenueRate::Hz60: return QStringLiteral("60.00");
    case backhaul::VenueRate::Hz50: return QStringLiteral("50");
  }
  return QString();
}

QStringList AppState::offRateNames() const {
  QStringList names;
  for (const DisplayRow& r : displays_.rows()) {
    if (r.rateState == QStringLiteral("differs")) names.push_back(r.title);
  }
  return names;
}

QStringList AppState::offRateHz() const {
  QStringList rates;
  const auto& rows = displays_.rows();
  for (int i = 0; i < rows.size() && i < screens_.size(); ++i) {
    if (rows[i].rateState == QStringLiteral("differs")) rates.push_back(QString::number(screens_[i].rate.hz, 'g', 4));
  }
  return rates;
}

bool AppState::roughRates() const {
  for (const DisplayRow& r : displays_.rows()) {
    if (r.rateRough) return true;
  }
  return false;
}

int AppState::outputsOffRate() const { return static_cast<int>(offRateNames().size()); }

bool AppState::canOpenDisplaySettings() const { return ::canOpenDisplaySettings(); }

void AppState::openDisplaySettings() {
  if (::openDisplaySettings()) return;
  notice_ = T("Windowsの画面設定を開けませんでした。スタートから「設定」を開いてください");
  emit changed();
}

void AppState::setMeetingId(const QString& text) {
  const QString value = text.left(kMaxLabelLength);
  if (value == meetingId_) return;
  meetingId_ = value;
  emit changed();
  emit settingsEdited();
}

void AppState::setJoinName(const QString& text) {
  const QString value = text.left(kMaxLabelLength);
  if (value == joinName_) return;
  joinName_ = value;
  emit changed();
  emit settingsEdited();
}

void AppState::setQualityAuto(bool on) {
  if (on == qualityAuto_) return;
  qualityAuto_ = on;
  emit changed();
  emit settingsEdited();
}

void AppState::setVideoDeviceName(const QString& name) {
  const QString value = name.left(kMaxZoomNameLength);
  if (value == videoDeviceName_) return;
  videoDeviceName_ = value;
  emit changed();
  emit settingsEdited();
}

void AppState::setReturnAsShare(bool share) {
  if (share == returnAsShare_) return;
  returnAsShare_ = share;
  emit changed();
  emit settingsEdited();
}

void AppState::setLanguage(const QString& language) {
  if (language == language_ || (language != QStringLiteral("en") && language != QStringLiteral("ja"))) return;
  language_ = language;
  emit languageChanged();
  emit changed();
  emit settingsEdited();
}

void AppState::setTellsArrivals(bool on) {
  if (on == tellsArrivals_) return;
  tellsArrivals_ = on;
  emit changed();
  emit settingsEdited();
}

void AppState::setChecksUpdates(bool on) {
  if (on == checksUpdates_) return;
  checksUpdates_ = on;
  emit changed();
  emit settingsEdited();
}

void AppState::setOscPort(int port) {
  if (port < 1024 || port > 65535 || port == oscPort_) return;
  oscPort_ = port;
  emit changed();
  emit settingsEdited();
}

void AppState::setTextSize(const QString& key) {
  backhaul::TextSize size = textSize_;
  if (!backhaul::parseTextSize(key.toStdString(), &size) || size == textSize_) return;
  textSize_ = size;
  emit changed();
  emit settingsEdited();
}

void AppState::setOscAllow(const QString& text) {
  const QString kept = text.left(kMaxOscAllowLength);
  if (kept == oscAllow_) return;
  oscAllow_ = kept;
  emit changed();
  emit settingsEdited();
}

void AppState::setHighContrast(bool on) {
  if (on == highContrast_) return;
  highContrast_ = on;
  emit changed();
  emit settingsEdited();
}

void AppState::setTouchMode(bool on) {
  if (on == touchMode_) return;
  touchMode_ = on;
  emit changed();
  emit settingsEdited();
}

void AppState::flashTags() {
  if (locked_) return;
  tagTimer_.start();  // pressing again within the time starts it over
  emit changed();
}

void AppState::setLocked(bool on) {
  if (on == locked_) return;
  locked_ = on;
  emit changed();
}

void AppState::outputMonitors(int* chosen, int* missing) const {
  QStringList keys;
  if (backhaul::singleOutput(role_)) {
    if (!roleScreen_.isEmpty()) keys.push_back(roleScreen_);
  } else if (gridMode_) {
    if (!gridScreen_.isEmpty()) keys.push_back(gridScreen_);
  } else {
    keys = slotByScreen_.keys();
  }
  int gone = 0;
  for (const QString& key : keys) {
    bool there = false;
    for (const ScreenInfo& s : screens_) there = there || s.key == key;
    if (!there) ++gone;
  }
  if (chosen != nullptr) *chosen = static_cast<int>(keys.size());
  if (missing != nullptr) *missing = gone;
}

void AppState::setRejoins(bool on) {
  if (on == rejoins_) return;
  rejoins_ = on;
  emit changed();
  emit settingsEdited();
}

void AppState::setReturnInAll(bool on) {
  if (on == returnInAll_) return;
  returnInAll_ = on;
  emit roleChanged();  // what this PC sends has changed, as it does with a change of role
  emit changed();
  emit settingsEdited();
}

void AppState::setSpareDeviceName(const QString& name) {
  const QString kept = name.left(kMaxZoomNameLength);
  if (kept == spareDeviceName_) return;
  spareDeviceName_ = kept;
  emit changed();
  emit settingsEdited();
}

void AppState::setMicDeviceName(const QString& name) {
  const QString value = name.left(kMaxZoomNameLength);
  if (value == micDeviceName_) return;
  micDeviceName_ = value;
  emit changed();
  emit settingsEdited();
}

void AppState::setSendQuality(int quality) {
  if (quality < 0 || quality > 2 || quality == sendQuality_) return;
  sendQuality_ = quality;
  emit changed();
  emit settingsEdited();
}

void AppState::setTestPicture(bool on) {
  if (on == testPicture_) return;
  testPicture_ = on;
  emit changed();
}

void AppState::setLimitOutputs(bool on) {
  if (on == limitOutputs_) return;
  limitOutputs_ = on;
  emit changed();
  emit settingsEdited();
}

void AppState::setAllMixChannel(int channel) {
  if (channel < 0 || channel > kMaxChannels || channel == allMixChannel_) return;
  allMixChannel_ = channel;
  emit changed();
  emit settingsEdited();
}

QString AppState::allMixWarning() const {
  if (allMixChannel_ <= 0) return QString();
  if (allMixChannel_ > audioChannels_) {
    return T("この機器にch %1はありません。全員ミックスは出ません。").arg(allMixChannel_);
  }
  std::vector<std::uint32_t> masks;
  for (const SlotRow& r : slots_.rows()) masks.push_back(r.channels);
  const std::vector<int> rows = backhaul::slotsOnChannel(masks, allMixChannel_ - 1);
  if (rows.empty()) return QString();
  QStringList names;
  for (const int row : rows) names.push_back(slots_.rows()[row].label);
  return T("ch %1は「%2」にも割り当てられています。その音に、全員ミックスが足されて出ます。").arg(allMixChannel_).arg(names.join(QStringLiteral("、")));
}

void AppState::setRecordFolder(const QString& folder) {
  const QString value = folder.left(kMaxPathLength);
  if (value == recordFolder_) return;
  recordFolder_ = value;
  emit changed();
  emit settingsEdited();
}

void AppState::setSendStereo(bool stereo) {
  if (stereo == sendStereo_) return;
  sendStereo_ = stereo;
  emit changed();
  emit settingsEdited();
}

void AppState::setAudioDeviceName(const QString& name) {
  const QString value = name.left(kMaxZoomNameLength);
  if (value == audioDeviceName_) return;
  // What was set up for the device being left is kept under its name, and the new device
  // gets back what it had. A device never used here starts without names and keeps the
  // assignments as they are (the names described the other device's channels).
  if (!value.isEmpty()) {
    if (!audioDeviceName_.isEmpty()) {
      backhaul::ChannelProfile mine;
      for (const QString& n : channelNames()) mine.names.push_back(n.toStdString());
      for (const SlotRow& r : slots_.rows()) mine.routes.push_back(r.channels);
      profiles_.store(audioDeviceName_.toStdString(), std::move(mine));
    }
    if (const backhaul::ChannelProfile* back = profiles_.find(value.toStdString())) {
      channelNames_.clear();
      for (const std::string& n : back->names) channelNames_.push_back(QString::fromStdString(n));
      while (channelNames_.size() < kMaxChannels) channelNames_.push_back(QString());
      for (int row = 0; row < slots_.rows().size() && row < static_cast<int>(back->routes.size()); ++row) {
        const quint32 mask = back->routes[static_cast<std::size_t>(row)];
        slots_.update(row, [mask](SlotRow& r) { r.channels = mask; });
      }
    } else {
      channelNames_.clear();
      for (int i = 0; i < kMaxChannels; ++i) channelNames_.push_back(QString());
    }
  }
  audioDeviceName_ = value;
  if (value.isEmpty() || value == spareDeviceName_) spareDeviceName_.clear();  // no spare without a main device, and none of itself
  emit changed();
  emit settingsEdited();
}
