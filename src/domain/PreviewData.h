#pragma once

#include <QImage>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QtGlobal>

namespace miaolan {
namespace domain {

enum class PreviewKind { Empty = 0, Text, Image, FileList, Unsupported };

struct PreviewFileItem {
    QString name;
    qint64 size = 0;
    bool isDir = false;
};

// 预览结果（不可变快照）：文本/图片/文件清单/不可预览，附标题与提示信息。
struct PreviewData {
    PreviewKind kind = PreviewKind::Empty;
    QString title;
    QString text;
    QImage image;
    QList<PreviewFileItem> files;
    QString message;
    // 多页图片（如 PDF 逐页）：非空时按页浏览，image 为首页的快捷别名。
    QList<QImage> pages;
    int totalPages = 0; // 文档实际总页数（可能大于已渲染的 pages.size()）
    // 分页按需加载：为 true 时 pages 是后续批次，UI 应追加到已有页面而不是替换。
    bool appendPages = false;
    // 检索页传入的匹配词：文本预览据此做黄底高亮，并支持在多个匹配间切换。
    QStringList highlightTerms;
};

} // namespace domain
} // namespace miaolan

Q_DECLARE_METATYPE(miaolan::domain::PreviewData)
