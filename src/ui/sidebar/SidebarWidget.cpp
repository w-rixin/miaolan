#include "ui/sidebar/SidebarWidget.h"

#include "ui/fileview/IconProvider.h"

#include <QAbstractItemView>
#include <QAction>
#include <QHash>
#include <QMenu>
#include <QTreeWidgetItem>

namespace miaolan {
namespace ui {

SidebarWidget::SidebarWidget(QWidget *parent)
    : QTreeWidget(parent)
{
    setHeaderHidden(true);
    setRootIsDecorated(true);
    setIndentation(10);
    setIconSize(QSize(16, 16));
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setContextMenuPolicy(Qt::CustomContextMenu);

    connect(this, &QTreeWidget::itemClicked, this, &SidebarWidget::onItemClicked);
    connect(this, &QTreeWidget::customContextMenuRequested, this, &SidebarWidget::onContextMenu);
}

void SidebarWidget::setPlaces(const QList<domain::Place> &places)
{
    clear();
    QHash<QString, QTreeWidgetItem *> sections;
    QStringList sectionOrder;
    for (const domain::Place &place : places) {
        QTreeWidgetItem *sectionItem = sections.value(place.section, nullptr);
        if (!sectionItem) {
            sectionItem = new QTreeWidgetItem(this);
            sectionItem->setText(0, place.section);
            sectionItem->setFlags(Qt::ItemIsEnabled);
            sections.insert(place.section, sectionItem);
            sectionOrder.append(place.section);
        }
        auto *item = new QTreeWidgetItem(sectionItem);
        item->setText(0, place.name);
        item->setToolTip(0, place.path);
        item->setData(0, PathRole, place.path);
        item->setData(0, FavoriteRole, place.isFavorite);
        QIcon icon = QIcon::fromTheme(place.iconName);
        if (icon.isNull()) {
            icon = folderIcon();
        }
        item->setIcon(0, icon);
    }
    expandAll();
}

void SidebarWidget::onItemClicked(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column);
    if (!item) {
        return;
    }
    const QString path = item->data(0, PathRole).toString();
    if (!path.isEmpty()) {
        emit placeActivated(path);
    }
}

void SidebarWidget::onContextMenu(const QPoint &position)
{
    QTreeWidgetItem *item = itemAt(position);
    if (!item || !item->data(0, FavoriteRole).toBool()) {
        return;
    }
    const QString path = item->data(0, PathRole).toString();
    QMenu menu(this);
    QAction *removeAction = menu.addAction(tr("移除收藏"));
    connect(removeAction, &QAction::triggered, this,
            [this, path]() { emit removeFavoriteRequested(path); });
    menu.exec(viewport()->mapToGlobal(position));
}

} // namespace ui
} // namespace miaolan
