#include "ui/fileview/IconGridDelegate.h"

#include "ui/fileview/RenameEditor.h"

#include <QFontMetrics>
#include <QIcon>
#include <QLineEdit>
#include <QPainter>
#include <QPalette>
#include <QStringList>
#include <QStyle>
#include <QStyleOptionViewItem>

namespace miaolan {
namespace ui {

namespace {

constexpr int kPadX = 5;
constexpr int kPadTop = 6;
constexpr int kPadBottom = 5;
constexpr int kIconGap = 4;
constexpr int kMaxTextLines = 2;
constexpr int kCornerRadius = 6;

// 逐字符按宽度换行（忽略控制字符）；中文按字断行，英文超宽时同样按字符断行。
QStringList wrapAll(const QString &text, const QFontMetrics &metrics, int width)
{
    QStringList lines;
    QString line;
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch.unicode() < 0x20) {
            continue;
        }
        if (!line.isEmpty() && metrics.horizontalAdvance(line + ch) > width) {
            lines.append(line);
            line = QString(ch);
        } else {
            line.append(ch);
        }
    }
    if (!line.isEmpty()) {
        lines.append(line);
    }
    return lines;
}

QRect iconRectFor(const QRect &cell, const QSize &decorationSize)
{
    int side = qMin(decorationSize.width(), decorationSize.height());
    if (side <= 0) {
        side = 48;
    }
    const int iconSide = qBound(16, side, qMax(16, cell.height() - kPadTop - kPadBottom));
    return QRect(cell.left() + (cell.width() - iconSide) / 2, cell.top() + kPadTop, iconSide,
                 iconSide);
}

int textTopFor(const QRect &iconRect)
{
    return iconRect.bottom() + 1 + kIconGap;
}

} // namespace

IconGridDelegate::IconGridDelegate(QObject *parent)
    : QStyledItemDelegate(parent), m_cellSize(defaultCellSize())
{
}

QSize IconGridDelegate::defaultCellSize()
{
    return cellSizeForIconSide(48);
}

QSize IconGridDelegate::cellSizeForIconSide(int side)
{
    // 单元宽度随图标边长线性增长，但保证至少能容纳两行文件名。
    return QSize(qMax(72, side + 56), qMax(80, side + 52));
}

void IconGridDelegate::setCellSize(const QSize &size)
{
    m_cellSize = size;
}

QSize IconGridDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    Q_UNUSED(option);
    Q_UNUSED(index);
    return m_cellSize;
}

void IconGridDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                             const QModelIndex &index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);

    const QRect cell = opt.rect;
    const QPalette::ColorGroup group =
        (opt.state & QStyle::State_Enabled) ? QPalette::Normal : QPalette::Disabled;
    const bool selected = (opt.state & QStyle::State_Selected) != 0;
    const bool hovered = (opt.state & QStyle::State_MouseOver) != 0;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    if (selected || hovered) {
        QColor fill = opt.palette.color(group, QPalette::Highlight);
        if (!selected) {
            fill.setAlpha(48);
        }
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        painter->drawRoundedRect(cell.adjusted(2, 2, -2, -2), kCornerRadius, kCornerRadius);
    }

    const QRect iconRect = iconRectFor(cell, opt.decorationSize);
    const QIcon icon = opt.icon;
    if (!icon.isNull()) {
        const QIcon::Mode mode =
            (opt.state & QStyle::State_Enabled) ? QIcon::Normal : QIcon::Disabled;
        icon.paint(painter, iconRect, Qt::AlignCenter, mode, QIcon::Off);
    }

    const QString text = opt.text;
    if (!text.isEmpty()) {
        const QFontMetrics metrics(opt.font);
        const int lineHeight = qMax(1, metrics.lineSpacing());
        const int textTop = textTopFor(iconRect);
        const int contentWidth = qMax(1, cell.width() - 2 * kPadX);
        const int availableHeight = cell.bottom() - kPadBottom - textTop + 1;
        const int maxLines = qBound(1, availableHeight / lineHeight, kMaxTextLines);

        QStringList lines = wrapAll(text, metrics, contentWidth);
        if (lines.size() > maxLines) {
            QString tail;
            for (int i = maxLines - 1; i < lines.size(); ++i) {
                tail += lines.at(i);
            }
            lines = lines.mid(0, maxLines - 1);
            lines.append(metrics.elidedText(tail, Qt::ElideRight, contentWidth));
        }

        painter->setFont(opt.font);
        painter->setPen(opt.palette.color(group, selected ? QPalette::HighlightedText
                                                          : QPalette::Text));
        for (int i = 0; i < lines.size(); ++i) {
            const QRect lineRect(cell.left() + kPadX, textTop + i * lineHeight, contentWidth,
                                 lineHeight);
            painter->drawText(lineRect, Qt::AlignHCenter | Qt::AlignVCenter, lines.at(i));
        }
    }

    painter->restore();
}

void IconGridDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    QStyledItemDelegate::setEditorData(editor, index);
    selectBaseNamePart(qobject_cast<QLineEdit *>(editor));
}

void IconGridDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                                            const QModelIndex &index) const
{
    Q_UNUSED(index);
    const QRect cell = option.rect;
    const int top = textTopFor(iconRectFor(cell, option.decorationSize));
    const int contentWidth = qMax(1, cell.width() - 2 * kPadX);
    const int lineHeight = qMax(1, QFontMetrics(option.font).lineSpacing());
    const int height = qBound(24, lineHeight + 8, qMax(24, cell.bottom() - kPadBottom - top + 1));
    editor->setGeometry(cell.left() + kPadX, top, contentWidth, height);
}

} // namespace ui
} // namespace miaolan
