#pragma once

#include <QStyledItemDelegate>

namespace miaolan {
namespace ui {

// 文件列表委托：组头行绘制整行底色 + 粗体标题；条目行沿用系统默认绘制。
class FileItemDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit FileItemDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};

} // namespace ui
} // namespace miaolan
