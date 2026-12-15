#pragma once

#include "domain/Place.h"

#include <QList>
#include <QTreeWidget>

namespace miaolan {
namespace ui {

// 侧栏：收藏 / 常用目录 / 挂载设备，点击在活动面板打开；收藏支持右键移除。
class SidebarWidget : public QTreeWidget
{
    Q_OBJECT

public:
    explicit SidebarWidget(QWidget *parent = nullptr);

    void setPlaces(const QList<domain::Place> &places);

signals:
    void placeActivated(const QString &path);
    void removeFavoriteRequested(const QString &path);

private slots:
    void onItemClicked(QTreeWidgetItem *item, int column);
    void onContextMenu(const QPoint &position);

private:
    static constexpr int PathRole = Qt::UserRole + 1;
    static constexpr int FavoriteRole = Qt::UserRole + 2;
};

} // namespace ui
} // namespace miaolan
