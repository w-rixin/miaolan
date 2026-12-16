#pragma once

#include "domain/FileEntry.h"

#include <QIcon>

namespace miaolan {
namespace ui {

// 图标提供者：优先 freedesktop 主题图标（自动适配麒麟/YX 主题），缺失时回退系统标准图标。
QIcon folderIcon();
// 空文件夹专用图标：在主题文件夹图标基础上着色为紫色。
QIcon emptyFolderIcon();
QIcon iconFor(const domain::FileEntry &entry);

} // namespace ui
} // namespace miaolan
