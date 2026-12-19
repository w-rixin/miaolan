#include "commands/PaneController.h"

#include "commands/MetadataController.h"
#include "domain/TabState.h"

namespace miaolan {
namespace commands {

void PaneController::setMetadataController(MetadataController *metadata)
{
    m_metadata = metadata;
    if (metadata) {
        connect(metadata, &MetadataController::metadataChanged, this, [this]() {
            if (hasMetadataFilter()) {
                scheduleOrder();
            }
        });
    }
}

void PaneController::setStarOnly(bool enabled)
{
    if (currentTab().starOnly == enabled) {
        return;
    }
    activeTabState().starOnly = enabled;
    emit viewStateChanged();
    scheduleOrder();
}

void PaneController::setColorFilter(const QString &colorKey)
{
    if (currentTab().colorFilter == colorKey) {
        return;
    }
    activeTabState().colorFilter = colorKey;
    emit viewStateChanged();
    scheduleOrder();
}

void PaneController::setTagFilter(const QString &tag)
{
    if (currentTab().tagFilter == tag) {
        return;
    }
    activeTabState().tagFilter = tag;
    emit viewStateChanged();
    scheduleOrder();
}

bool PaneController::hasMetadataFilter() const
{
    const domain::TabState &tab = currentTab();
    return tab.starOnly || !tab.colorFilter.isEmpty() || !tab.tagFilter.isEmpty();
}

} // namespace commands
} // namespace miaolan
