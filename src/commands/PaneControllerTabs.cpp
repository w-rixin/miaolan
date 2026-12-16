#include "commands/PaneController.h"

namespace miaolan {
namespace commands {

void PaneController::moveTab(int from, int to)
{
    const int count = m_state.tabs.size();
    if (from < 0 || to < 0 || from >= count || to >= count || from == to) {
        return;
    }
    m_state.tabs.move(from, to);
    if (m_state.activeTab == from) {
        m_state.activeTab = to;
    } else if (from < m_state.activeTab && to >= m_state.activeTab) {
        --m_state.activeTab;
    } else if (from > m_state.activeTab && to <= m_state.activeTab) {
        ++m_state.activeTab;
    }
    emit tabListChanged();
}

void PaneController::closeOtherTabs(int keepIndex)
{
    if (keepIndex < 0 || keepIndex >= m_state.tabs.size() || m_state.tabs.size() <= 1) {
        return;
    }
    const bool activeClosed = m_state.activeTab != keepIndex;
    const domain::TabState kept = m_state.tabs.at(keepIndex);
    m_state.tabs = QList<domain::TabState>{kept};
    m_state.activeTab = 0;
    emit tabListChanged();
    if (activeClosed) {
        clearSelection();
        reload(false);
        emit currentTabChanged();
        emit historyChanged();
        emit viewStateChanged();
    }
}

void PaneController::closeTabsRightOf(int index)
{
    if (index < 0 || index >= m_state.tabs.size() - 1) {
        return;
    }
    const bool activeRemoved = m_state.activeTab > index;
    if (activeRemoved) {
        m_state.activeTab = index;
    }
    m_state.tabs = m_state.tabs.mid(0, index + 1);
    emit tabListChanged();
    if (activeRemoved) {
        clearSelection();
        reload(false);
        emit currentTabChanged();
        emit historyChanged();
        emit viewStateChanged();
    }
}

} // namespace commands
} // namespace miaolan
