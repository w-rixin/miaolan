#pragma once

#include "domain/FileMetadata.h"

#include <QColor>
#include <QIcon>
#include <QString>

namespace miaolan {
namespace ui {

// 元数据视觉映射：预设颜色键 → 列表前景色/色块图标/中文名，以及星级文本。
QColor metadataColor(const QString &key);
QIcon metadataColorIcon(const QString &key);
QString metadataColorLabel(const QString &key);
QString metadataStars(int rating);
// 列表名称列的工具提示：名称 + 标签/星级/颜色/描述（无标注时仅返回名称）。
QString metadataTooltip(const QString &title, const domain::FileMetadata &meta);

} // namespace ui
} // namespace miaolan
