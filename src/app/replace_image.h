// Looks at the picture chosen as a slot's stand-in for a dropped line: is the file there,
// can it be read, is it of a size the program accepts. The rules for sizes are in core.
#pragma once

#include <QString>

#include "core/image_rules.h"

struct ReplaceImageInfo {
  bool found = false;  // the file exists
  backhaul::ReplaceImageCheck check = backhaul::ReplaceImageCheck::Unreadable;
  int width = 0;
  int height = 0;
  bool usable() const { return found && check == backhaul::ReplaceImageCheck::Good; }
};

// Reads only the file's header (PNG and JPEG), never the whole picture.
ReplaceImageInfo inspectReplaceImage(const QString& path);

// The line shown under the picture's name: what is wrong, or its size when it is fine.
QString replaceImageLine(const ReplaceImageInfo& info);
