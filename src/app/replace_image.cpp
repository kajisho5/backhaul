#include "replace_image.h"

#include <QFileInfo>
#include <QImageReader>

#include "dictionary_translator.h"

ReplaceImageInfo inspectReplaceImage(const QString& path) {
  ReplaceImageInfo info;
  if (path.isEmpty()) return info;
  const QFileInfo file(path);
  info.found = file.isFile();
  if (!info.found) return info;
  QImageReader reader(path);
  const QByteArray format = reader.format();
  if (format == "png" || format == "jpeg") {
    const QSize size = reader.size();
    info.width = size.width();
    info.height = size.height();
  }
  info.check = backhaul::checkReplaceImage(info.width, info.height, file.size());
  return info;
}

QString replaceImageLine(const ReplaceImageInfo& info) {
  using backhaul::ReplaceImageCheck;
  if (!info.found) return T("見つかりません");
  switch (info.check) {
    case ReplaceImageCheck::Good: return T("%1×%2 · 見つかりました").arg(info.width).arg(info.height);
    case ReplaceImageCheck::Unreadable: return T("画像として読めません（PNG・JPEGのみ）");
    case ReplaceImageCheck::TooLarge:
      return T("大きすぎます（%1×%2。上限 %3×%3）").arg(info.width).arg(info.height).arg(backhaul::kMaxReplaceImageSide);
    case ReplaceImageCheck::TooHeavy: return T("ファイルが大きすぎます（上限 %1MB）").arg(backhaul::kMaxReplaceImageBytes / (1024 * 1024));
  }
  return {};
}
