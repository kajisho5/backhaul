#include "snapshot_controller.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImage>

#include "app_state.h"
#include "core/png_writer.h"
#include "dictionary_translator.h"
#include "frame_store.h"

SnapshotController::SnapshotController(AppState& app, FrameStore& frames, QObject* parent)
    : QObject(parent), app_(app), frames_(frames) {
  // The pictures arrive on another thread; this object lives on the screen's thread, so the
  // connection is queued by itself.
  connect(&frames_, &FrameStore::frameReady, this, [this] { refresh(); });
  connect(app_.slotList(), &QAbstractItemModel::modelReset, this, [this] { refresh(); });
  connect(app_.slotList(), &QAbstractItemModel::rowsInserted, this, [this] { refresh(); });
  connect(app_.slotList(), &QAbstractItemModel::rowsRemoved, this, [this] { refresh(); });
  refresh();
}

qint64 SnapshotController::nowMs() const { return clock_ != nullptr ? clock_() : QDateTime::currentMSecsSinceEpoch(); }

void SnapshotController::refresh() {
  const int count = app_.slotList()->rows().size();
  QVariantList ready;
  for (int i = 0; i < count; ++i) ready.append(!frames_.latest(i).isNull());
  while (texts_.size() < count) {
    texts_.append(QString());
    failed_.append(false);
  }
  if (ready != ready_) {
    ready_ = ready;
    emit changed();
  }
}

void SnapshotController::setLine(int row, const QString& text, bool failed) {
  if (row < 0 || row >= texts_.size()) return;
  texts_[row] = text;
  failed_[row] = failed;
  emit changed();
}

void SnapshotController::save(int row) {
  const auto& rows = app_.slotList()->rows();
  refresh();
  if (row < 0 || row >= rows.size()) return;
  QImage image = frames_.latest(row);
  if (image.isNull()) {
    setLine(row, T("この枠には保存できる映像がありません"), true);
    return;
  }
  // The pictures are 32-bit with the colours in B, G, R order; anything else is turned into that.
  if (image.format() != QImage::Format_RGB32 && image.format() != QImage::Format_ARGB32) {
    image = image.convertToFormat(QImage::Format_RGB32);
  }
  const QString folder = app_.recordFolder();
  if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
    setLine(row,
            folder.isEmpty() ? T("保存先のフォルダが選ばれていません（設定の「音」で選びます）")
                             : T("保存先のフォルダが見つかりません（設定の「音」で選び直します）"),
            true);
    return;
  }
  const QString stamp = QDateTime::fromMSecsSinceEpoch(nowMs()).toString(QStringLiteral("yyyyMMdd-HHmmss"));
  // A file of that name is never replaced: saving again within the same second gets "-2", "-3"...
  QString name;
  QString path;
  for (int attempt = 1; attempt < 100; ++attempt) {
    name = QString::fromStdString(backhaul::snapshotFileName(stamp.toStdString(), rows[row].number.toStdString(), attempt));
    path = QDir(folder).filePath(name);
    if (!QFileInfo::exists(path)) break;
  }
  backhaul::IoError error;
  if (!backhaul::savePngFromBgra(QDir::toNativeSeparators(path).toUtf8().toStdString(), image.constBits(), image.width(),
                                 image.height(), static_cast<std::size_t>(image.bytesPerLine()), &error)) {
    setLine(row,
            error.diskFull ? T("保存できませんでした：保存先の空きがありません")
                           : T("保存できませんでした：ファイルを書けませんでした（%1）").arg(QString::fromStdString(error.text)),
            true);
    return;
  }
  setLine(row, T("保存しました：%1").arg(name), false);
}
