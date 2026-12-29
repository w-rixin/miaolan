#include "commands/WorkspaceController.h"

#include "commands/PaneController.h"
#include "domain/LayoutConfig.h"
#include "domain/PaneState.h"

#include <QList>
#include <QtGlobal>

namespace miaolan {
namespace commands {

domain::LayoutConfig WorkspaceController::layout() const
{
    domain::LayoutConfig config;
    if (m_splitterSizes.size() == 2) {
        config.splitterSizes = m_splitterSizes;
    } else {
        // 用户尚未拖动分栏时给出与界面初始一致的默认比例，保证另存的布局可完整复现。
        config.splitterSizes = QList<int>{600, 600};
    }
    config.dualPane = m_dualPane;
    config.activePane = m_activePane;
    config.previewVisible = m_previewVisible;
    if (m_panes[0]) {
        config.panes[0] = m_panes[0]->state();
    }
    if (m_panes[1]) {
        config.panes[1] = m_panes[1]->state();
    }
    return config;
}

void WorkspaceController::applyLayout(const domain::LayoutConfig &config)
{
    for (int index = 0; index < 2; ++index) {
        if (m_panes[index]) {
            m_panes[index]->applyState(config.panes[index]);
        }
    }

    QList<int> sizes;
    for (int size : config.splitterSizes) {
        if (size > 0 && sizes.size() < 2) {
            sizes.append(size);
        }
    }
    if (sizes.size() == 2) {
        m_splitterSizes = sizes;
    }

    const bool dual = config.dualPane;
    int active = qBound(0, config.activePane, 1);
    if (!dual) {
        active = 0;
    }
    const bool activeChanged = m_activePane != active;
    const bool dualChanged = m_dualPane != dual;
    m_activePane = active;
    m_dualPane = dual;
    if (activeChanged) {
        emit activePaneChanged(m_activePane);
    }
    if (dualChanged) {
        emit dualPaneChanged(m_dualPane);
    }
    setPreviewVisible(config.previewVisible);
    emit layoutApplied();
    emit layoutChanged();
}

void WorkspaceController::setSplitterSizes(const QList<int> &sizes)
{
    if (sizes == m_splitterSizes || sizes.size() != 2) {
        return;
    }
    m_splitterSizes = sizes;
    emit layoutChanged();
}

} // namespace commands
} // namespace miaolan
