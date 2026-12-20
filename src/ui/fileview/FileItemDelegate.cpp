#include "ui/fileview/FileItemDelegate.h"

#include "ui/fileview/FileListModel.h"
#include "ui/fileview/RenameEditor.h"

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QFontMetrics>
#include <QLineEdit>
#include <QPainter>
#include <QPoint>
#include <QPalette>
#include <QRect>
#include <QStyle>
#include <QStyleOptionViewItem>

namespace miaolan {
namespace ui {

namespace {

constexpr int kRowCornerRadius = 4;

// 绘制条目行的圆角背景：斑马纹为整行交替底色，悬停为半透明高亮，选中为高亮底。
// 内容（图标/文字/颜色标签）仍由基类绘制，这里只处理背景形状。
QColor rowBackground(const QStyleOptionViewItem &opt, const QPalette &palette)
{
    const bool selected = (opt.state & QStyle::State_Selected) != 0;
    const bool hovered = (opt.state & QStyle::State_MouseOver) != 0;
    if (selected) {
        return palette.color(QPalette::Highlight);
    }
    if (hovered) {
        QColor fill = palette.color(QPalette::Highlight);
        fill.setAlpha(48);
        return fill;
    }
    if (opt.features & QStyleOptionViewItem::Alternate) {
        return palette.color(QPalette::AlternateBase);
    }
    return QColor();
}

} // namespace

FileItemDelegate::FileItemDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void FileItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                             const QModelIndex &index) const
{
    if (!index.data(FileListModel::GroupRowRole).toBool()) {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        // 文件夹内联展开：按层级缩进，折叠/展开三角绘制在名称列最左侧。
        const int depth = index.data(FileListModel::TreeDepthRole).toInt();
        const int expandState = index.data(FileListModel::ExpandStateRole).toInt();
        const int indent = depth * 16;
        const bool hasArrow = expandState > 0 && index.column() == 0;
        if (indent > 0 || hasArrow) {
            if (hasArrow) {
                // 与左侧边栏 QTreeWidget 使用同一系统主题箭头（PE_IndicatorBranch），
                // 避免手绘三角与侧栏风格不一致；命中区域与绘制区域保持对齐。
                painter->save();
                QStyleOptionViewItem branch(opt);
                branch.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver);
                branch.state |= QStyle::State_Children;
                if (expandState == 2) {
                    branch.state |= QStyle::State_Open;
                }
                const int arrowX = option.rect.left() + 3 + indent;
                const QRect branchRect(arrowX, option.rect.center().y() - 8, 16, 16);
                branch.rect = branchRect;
                QApplication::style()->drawPrimitive(QStyle::PE_IndicatorBranch, &branch, painter,
                                                     option.widget);
                painter->restore();
            }
            opt.rect.adjust(indent + (hasArrow ? 18 : 0), 0, 0, 0);
        }

        const bool selected = (opt.state & QStyle::State_Selected) != 0;
        const QColor background = rowBackground(opt, opt.palette);

        // 先把调色板背景色与选中态置空，交给本函数绘制圆角底；基类只画图标与文字。
        QPalette contentPalette = opt.palette;
        contentPalette.setColor(QPalette::Base, QColor(0, 0, 0, 0));
        contentPalette.setColor(QPalette::AlternateBase, QColor(0, 0, 0, 0));
        if (selected) {
            contentPalette.setColor(QPalette::Text, opt.palette.color(QPalette::HighlightedText));
        }
        opt.palette = contentPalette;
        opt.state &= ~QStyle::State_Selected;
        // 交出 hover 背景绘制权，避免系统半透明底与本委托圆角底叠加。
        opt.state &= ~QStyle::State_MouseOver;

        painter->save();
        if (background.isValid()) {
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QBrush(background));
            painter->drawRoundedRect(opt.rect.adjusted(1, 1, -1, -1), kRowCornerRadius,
                                     kRowCornerRadius);
        }
        painter->restore();

        QStyledItemDelegate::paint(painter, opt, index);
        return;
    }

    painter->save();
    const QPalette &palette = option.palette;
    painter->fillRect(option.rect, palette.color(QPalette::AlternateBase));
    if (index.column() == 0) {
        QFont font = option.font;
        font.setBold(true);
        painter->setFont(font);
        painter->setPen(palette.color(QPalette::WindowText));
        const QRect textRect = option.rect.adjusted(8, 0, -8, 0);
        const QString title = index.data(FileListModel::GroupTitleRole).toString();
        const QFontMetrics metrics(font);
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                          metrics.elidedText(title, Qt::ElideRight, textRect.width()));
    }
    painter->restore();
}

QSize FileItemDelegate::sizeHint(const QStyleOptionViewItem &option,
                                 const QModelIndex &index) const
{
    if (index.data(FileListModel::GroupRowRole).toBool()) {
        return QSize(0, 26);
    }
    return QStyledItemDelegate::sizeHint(option, index);
}

void FileItemDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    QStyledItemDelegate::setEditorData(editor, index);
    selectBaseNamePart(qobject_cast<QLineEdit *>(editor));
}

} // namespace ui
} // namespace miaolan
