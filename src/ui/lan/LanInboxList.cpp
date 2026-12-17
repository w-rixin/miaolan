#include "ui/lan/LanInboxList.h"

#include <QAbstractItemView>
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

QMimeData *LanInboxList::mimeData(const QList<QListWidgetItem *> &items) const
{
    auto *data = new QMimeData();
    QList<QUrl> urls;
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
        }
    }
    // 有可归档路径时只放 URL：FileView::handleDrop 识别 hasUrls 并按本地文件复制。
    if (!urls.isEmpty()) {
        data->setUrls(urls);
    } else {
        QStringList labels;
        for (QListWidgetItem *item : items) {
            if (item) {
                labels.append(item->text());
            }
        }
        data->setText(labels.join(QLatin1Char('\n')));
    }
    return data;
}

Qt::DropActions LanInboxList::supportedDragActions() const
{
    return Qt::CopyAction;
}

} // namespace ui
} // namespace miaolan
