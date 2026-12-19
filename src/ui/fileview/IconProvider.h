#pragma once

#include "domain/FileEntry.h"

#include <QIcon>
#include <QString>

#include <functional>

namespace miaolan {
namespace ui {

// 缩略图回调：由应用组合根注入（调用 services 层），UI 不直接依赖 services。
// 入参为源文件绝对路径与期望边长，返回有效 QIcon 表示成功。
using ThumbnailFetcher = std::function<QIcon(const QString &, int)>;
void setThumbnailFetcher(ThumbnailFetcher fetcher);
bool hasThumbnailFetcher();
// 尝试取缩略图；未注入回调或失败时返回空 QIcon。
QIcon thumbnailFor(const QString &sourcePath, int side);

// 图标提供者：优先 freedesktop 主题图标（自动适配麒麟/YX 主题），缺失时回退系统标准图标。
QIcon folderIcon();
// 空文件夹专用图标：在主题文件夹图标基础上着色为紫色。
QIcon emptyFolderIcon();
QIcon iconFor(const domain::FileEntry &entry);

} // namespace ui
} // namespace miaolan
