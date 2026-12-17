#include "ui/lan/LanInboxList.h"

#include <QAbstractItemView>
#include <QDrag>
#include <QListWidgetItem>
#include <QMimeData>
#include <QStringList>
#include <QUrl>

namespace miaolan {
namespace ui {

LanInboxList::LanInboxList(QWidget *parent)
    : QListWidget(parent)
{
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::DragOnly);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
}

void LanInboxList::startDrag(Qt::DropActions supportedActions)
{
    const QList<QListWidgetItem *> items = selectedItems();
    QList<QUrl> urls;
    QStringList labels;
    for (QListWidgetItem *item : items) {
        if (!item) {
            continue;
        }
        const QString path = item->data(Qt::UserRole + 1).toString();
        if (path.isEmpty()) {
            continue;
        }
        const QUrl url = QUrl::fromLocalFile(path);
        if (!urls.contains(url)) {
            urls.append(url);
            labels.append(item->text());
        }
    }
    if (urls.isEmpty()) {
        QListWidget::startDrag(supportedActions);
        return;
    }
    auto *mime = new QMimeData();
    mime->setUrls(urls);
    mime->setText(labels.join(QLatin1Char('\n')));
    auto *drag = new QDrag(this);
    drag->setMimeData(mime);
    drag->exec(supportedActions, Qt::CopyAction);
}

} // namespace ui
} // namespace miaolan
