#pragma once

#include "domain/FileEntry.h"

#include <QIcon>

namespace miaolan {
namespace ui {

// 图标提供者：优先 freedesktop 主题图标（自动适配麒麟/YX 主题），缺失时回退系统标准图标。
QIcon folderIcon();
QIcon iconFor(const domain::FileEntry &entry);

} // namespace ui
} // namespace miaolan
