#include "ui/fileview/FileItemDelegate.h"

#include "ui/fileview/FileListModel.h"
#include "ui/fileview/RenameEditor.h"

#include <QFontMetrics>
#include <QLineEdit>
#include <QPainter>

namespace miaolan {
namespace ui {

FileItemDelegate::FileItemDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void FileItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                             const QModelIndex &index) const
{
    if (!index.data(FileListModel::GroupRowRole).toBool()) {
        QStyledItemDelegate::paint(painter, option, index);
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
