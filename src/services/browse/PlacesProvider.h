#pragma once

#include "domain/Place.h"
#include "services/browse/Favorites.h"

#include <QList>

namespace miaolan {
namespace services {

// 组装侧栏位置列表：收藏 → 常用目录 → 挂载设备。
class PlacesProvider
{
public:
    static QList<domain::Place> build(const Favorites &favorites);
};

} // namespace services
} // namespace miaolan
