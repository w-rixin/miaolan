#pragma once

#include "domain/Place.h"

#include <QIcon>
#include <QList>
#include <QStringList>
#include <QTreeWidget>

#include <functional>
#include <utility>

namespace miaolan {
namespace ui {

// 侧栏：收藏 / 常用目录 / 挂载设备，点击在活动面板打开；
// 收藏与常用文件夹可逐级展开/折叠浏览子文件夹（按需懒加载）；收藏支持右键移除。
class SidebarWidget : public QTreeWidget
{
    Q_OBJECT

public:
    using DirectoryLister = std::function<QStringList(const QString &path, int limit)>;

    explicit SidebarWidget(QWidget *parent = nullptr);

    void setDirectoryLister(DirectoryLister lister) { m_lister = std::move(lister); }
    void setPlaces(const QList<domain::Place> &places);

signals:
    void placeActivated(const QString &path);
    void removeFavoriteRequested(const QString &path);

private slots:
    void onItemClicked(QTreeWidgetItem *item, int column);
    void onItemExpanded(QTreeWidgetItem *item);
    void onContextMenu(const QPoint &position);

private:
    QTreeWidgetItem *createDirectoryItem(const QString &name, const QString &path,
                                         const QIcon &icon, bool favorite);
    void ensureChildren(QTreeWidgetItem *item);

    static constexpr int PathRole = Qt::UserRole + 1;
    static constexpr int FavoriteRole = Qt::UserRole + 2;
    static constexpr int LoadedRole = Qt::UserRole + 3;
    static constexpr int PlaceholderRole = Qt::UserRole + 4;

    DirectoryLister m_lister;
};

} // namespace ui
} // namespace miaolan
