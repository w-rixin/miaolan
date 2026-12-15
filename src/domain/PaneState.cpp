#include "domain/PaneState.h"

#include <QJsonArray>
#include <QJsonValue>

namespace miaolan {
namespace domain {
namespace {

QString key(const char *name)
{
    return QString::fromLatin1(name);
}

} // namespace

QJsonObject PaneState::toJson() const
{
    QJsonObject object;
    QJsonArray tabArray;
    for (const TabState &tab : tabs) {
        tabArray.append(tab.toJson());
    }
    object.insert(key("tabs"), tabArray);
    object.insert(key("activeTab"), activeTab);
    object.insert(key("treeVisible"), treeVisible);
    return object;
}

PaneState PaneState::fromJson(const QJsonObject &object)
{
    PaneState state;
    const QJsonArray tabArray = object.value(key("tabs")).toArray();
    for (const QJsonValue &value : tabArray) {
        if (value.isObject()) {
            state.tabs.append(TabState::fromJson(value.toObject()));
        }
    }
    state.activeTab = object.value(key("activeTab")).toInt(0);
    if (!state.tabs.isEmpty()) {
        state.activeTab = qBound(0, state.activeTab, state.tabs.size() - 1);
    } else {
        state.activeTab = 0;
    }
    state.treeVisible = object.value(key("treeVisible")).toBool(false);
    return state;
}

} // namespace domain
} // namespace miaolan
