#include "commands/PaneController.h"

#include "domain/PaneState.h"
#include "domain/TabState.h"

#include <QDir>
#include <QtGlobal>

namespace miaolan {
namespace commands {
namespace {

// 空面板回退主目录；路径为空白的标签同样回退；活动标签夹紧到合法范围。
domain::PaneState normalizedState(const domain::PaneState &raw)
{
    domain::PaneState state = raw;
    if (state.tabs.isEmpty()) {
        domain::TabState tab;
        tab.path = QDir::homePath();
        state.tabs.append(tab);
    }
    for (domain::TabState &tab : state.tabs) {
        if (tab.path.trimmed().isEmpty()) {
            tab.path = QDir::homePath();
        }
    }
    state.activeTab = qBound(0, state.activeTab, state.tabs.size() - 1);
    return state;
}

} // namespace

void PaneController::applyState(const domain::PaneState &state)
{
    domain::PaneState next = normalizedState(state);
    const bool hadSelection = !m_selectedNames.isEmpty();
    m_pendingSelection.clear();
    m_selectedNames.clear();
    m_state = next;
    ++m_orderSeq;
    reload(false);
    emit tabListChanged();
    emit currentTabChanged();
    emit historyChanged();
    emit viewStateChanged();
    if (hadSelection) {
        emit selectionChanged();
    }
}

} // namespace commands
} // namespace miaolan
