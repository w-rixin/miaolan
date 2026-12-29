#include "ui/sidebar/SidebarWidget.h"

#include "infra/PathUtils.h"
#include "ui/fileview/IconProvider.h"

#include <QAbstractItemView>
#include <QAction>
#include <QHash>
#include <QIcon>
#include <QMenu>
#include <QTreeWidgetItem>

namespace miaolan {
namespace ui {
namespace {

constexpr int kMaxChildren = 300;

} // namespace

SidebarWidget::SidebarWidget(QWidget *parent)
    : QTreeWidget(parent)
{
    setHeaderHidden(true);
    setRootIsDecorated(true);
    setIndentation(12);
    setIconSize(QSize(16, 16));
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setContextMenuPolicy(Qt::CustomContextMenu);

    connect(this, &QTreeWidget::itemClicked, this, &SidebarWidget::onItemClicked);
    connect(this, &QTreeWidget::itemExpanded, this, &SidebarWidget::onItemExpanded);
    connect(this, &QTreeWidget::customContextMenuRequested, this, &SidebarWidget::onContextMenu);
}

QTreeWidgetItem *SidebarWidget::createDirectoryItem(const QString &name, const QString &path,
                                                    const QIcon &icon, bool favorite)
{
    auto *item = new QTreeWidgetItem();
    item->setText(0, name);
    item->setToolTip(0, path);
    item->setData(0, PathRole, path);
    item->setData(0, FavoriteRole, favorite);
    item->setData(0, LoadedRole, false);
    item->setIcon(0, icon);
    // 操作类伪路径（如「添加网络位置…」）不显示展开箭头。
    if (!path.isEmpty() && !path.startsWith(QStringLiteral("network://"))) {
        // 占位子项让节点显示展开箭头，首次展开时再真正枚举子目录。
        auto *placeholder = new QTreeWidgetItem(item);
        placeholder->setData(0, PlaceholderRole, true);
        placeholder->setFlags(Qt::NoItemFlags);
    }
    return item;
}

void SidebarWidget::setPlaces(const QList<domain::Place> &places)
{
    clear();
    QHash<QString, QTreeWidgetItem *> sections;
    for (const domain::Place &place : places) {
        QTreeWidgetItem *sectionItem = sections.value(place.section, nullptr);
        if (!sectionItem) {
            sectionItem = new QTreeWidgetItem(this);
            sectionItem->setText(0, place.section);
            sectionItem->setFlags(Qt::ItemIsEnabled);
            sections.insert(place.section, sectionItem);
        }
        QIcon icon = QIcon::fromTheme(place.iconName);
        if (icon.isNull()) {
            icon = folderIcon();
        }
        sectionItem->addChild(createDirectoryItem(place.name, place.path, icon, place.isFavorite));
    }
    // 只展开分组标题，文件夹本身保持折叠，由用户按需展开查看子文件夹。
    for (int index = 0; index < topLevelItemCount(); ++index) {
        topLevelItem(index)->setExpanded(true);
    }
}

void SidebarWidget::ensureChildren(QTreeWidgetItem *item)
{
    if (!item || item->data(0, PlaceholderRole).toBool()) {
        return;
    }
    const QString path = item->data(0, PathRole).toString();
    if (path.isEmpty() || item->data(0, LoadedRole).toBool()) {
        return;
    }
    item->setData(0, LoadedRole, true);
    while (item->childCount() > 0) {
        delete item->takeChild(0);
    }
    if (!m_lister) {
        return;
    }
    const QStringList names = m_lister(path, kMaxChildren);
    QIcon icon = QIcon::fromTheme(QStringLiteral("folder"));
    if (icon.isNull()) {
        icon = folderIcon();
    }
    for (const QString &name : names) {
        if (name.isEmpty()) {
            continue;
        }
        item->addChild(createDirectoryItem(name, path::child(path, name), icon, false));
    }
}

void SidebarWidget::onItemExpanded(QTreeWidgetItem *item)
{
    ensureChildren(item);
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
