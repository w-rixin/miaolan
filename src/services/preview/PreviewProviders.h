#pragma once

#include "domain/PreviewData.h"

#include <QByteArray>
#include <QString>

namespace miaolan {
namespace services {
namespace preview {

domain::PreviewData makeTextPreview(const QString &path);
// CSV/TSV 表格文本预览（按分隔符对齐为等宽列）；Markdown 去标记后的正文预览。
domain::PreviewData makeCsvPreview(const QString &path, bool tabSeparated);
domain::PreviewData makeMarkdownPreview(const QString &path);
domain::PreviewData makeImagePreview(const QString &path);
domain::PreviewData makeDocumentPreview(const QString &path, const QString &suffix);
domain::PreviewData makePdfPreview(const QString &path);
domain::PreviewData makeArchivePreview(const QString &path);
// 压缩包伪路径 archive:<包>!/<条目> 的只读预览（包内文本/图片，或子目录提示）。
domain::PreviewData makeArchiveEntryPreview(const QString &pseudoPath);
// 由已读取的字节构建文本/图片预览（供压缩包内条目等无本地路径场景复用）。
domain::PreviewData makeTextPreviewFromBytes(const QString &title, const QByteArray &sample,
                                             qint64 totalSize);
domain::PreviewData makeImagePreviewFromBytes(const QString &title, const QByteArray &data);

} // namespace preview
} // namespace services
} // namespace miaolan
