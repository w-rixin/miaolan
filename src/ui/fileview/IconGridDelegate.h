#pragma once

#include <QSize>
#include <QStyledItemDelegate>

class QPainter;

namespace miaolan {
namespace ui {

// 大图标视图委托：自绘圆角选中/悬停底、图标与最多两行居中文件名。
// 不走 QListView IconMode 的默认文字排版，避免长文件名在图标宽度约束下只剩一两个字。
class IconGridDelegate : public QStyledItemDelegate
{
public:
    explicit IconGridDelegate(QObject *parent = nullptr);

    // 图标网格单元的固定尺寸（与 FileView 的 gridSize 保持一致）。
    static QSize cellSize();

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    // 内联重命名：默认选中主文件名，编辑框落在图标下方的文本区内。
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;
};

} // namespace ui
} // namespace miaolan
