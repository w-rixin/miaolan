#include "ui/fileview/MillerView.h"

#include "domain/ColumnEntry.h"
#include "ui/fileview/IconProvider.h"

#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QLayoutItem>
#include <QListView>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QWidget>

namespace miaolan {
namespace ui {
namespace {

constexpr int kPathRole = Qt::UserRole + 1;
constexpr int kDirRole = Qt::UserRole + 2;
constexpr int kColumnWidth = 168;

} // namespace

void MillerView::appendColumn(const QString &path)
{
    if (!m_provider) {
        return;
    }
    const QList<domain::ColumnEntry> entries = m_provider(path);
    auto *list = new QListView(m_columnsHost);
    list->setObjectName(QStringLiteral("millerColumn"));
    list->setFixedWidth(kColumnWidth);
    list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setUniformItemSizes(true);

    auto *model = new QStandardItemModel(list);
    for (const domain::ColumnEntry &item : entries) {
        auto *row = new QStandardItem(iconFor(item.entry), item.entry.name);
        row->setData(item.path, kPathRole);
        row->setData(item.entry.isDir, kDirRole);
        row->setToolTip(item.entry.name);
        model->appendRow(row);
    }
    list->setModel(model);
    connect(list, &QListView::clicked, this, &MillerView::onColumnClicked);
    connect(list, &QListView::doubleClicked, this, &MillerView::onColumnDoubleClicked);

    m_columnsLayout->insertWidget(m_columnsLayout->count() - 1, list);
    scrollToEnd();
}

void MillerView::onColumnClicked(const QModelIndex &index)
{
    if (!index.isValid()) {
        return;
    }
    const QString path = index.data(kPathRole).toString();
    const bool isDir = index.data(kDirRole).toBool();
    if (path.isEmpty()) {
        return;
    }
    if (!isDir) {
        emit fileActivated(path);
        return;
    }
    // 展开：截断该列右侧的所有列，再追加子目录列。
    auto *list = qobject_cast<QListView *>(sender());
    if (!list) {
        return;
    }
    const int clickedPos = m_columnsLayout->indexOf(list);
    while (m_columnsLayout->count() > clickedPos + 2) {
        QLayoutItem *item = m_columnsLayout->takeAt(clickedPos + 1);
        if (item) {
            if (QWidget *widget = item->widget()) {
                widget->deleteLater();
            }
            delete item;
        }
    }
    appendColumn(path);
}

void MillerView::onColumnDoubleClicked(const QModelIndex &index)
{
    if (!index.isValid()) {
        return;
    }
    const QString path = index.data(kPathRole).toString();
    if (path.isEmpty()) {
        return;
    }
    if (index.data(kDirRole).toBool()) {
        emit directoryActivated(path);
    } else {
        emit fileActivated(path);
    }
}

} // namespace ui
} // namespace miaolan
