#include "commands/WorkspaceController.h"

#include "commands/CommandRegistry.h"
#include "commands/LanchatSendController.h"
#include "commands/PaneController.h"

#include <QDebug>
#include <QKeySequence>

namespace miaolan {
namespace commands {

void WorkspaceController::swapPanes()
{
    if (!m_dualPane || !m_panes[0] || !m_panes[1]) {
        return;
    }
    const domain::PaneState left = m_panes[0]->state();
    const domain::PaneState right = m_panes[1]->state();
    m_panes[0]->applyState(right);
    m_panes[1]->applyState(left);
    // 焦点跟随内容：交换后活动栏索引取反，保持用户原本正在看的目录仍为焦点。
    setActivePane(m_activePane == 0 ? 1 : 0);
    emit layoutChanged();
}

void WorkspaceController::registerExtraCommands(CommandRegistry *registry)
{
    if (!registry) {
        return;
    }
    registry->registerCommand(QStringLiteral("view.swap_panes"), tr("交换左右栏"), [this]() {
        swapPanes();
    }, QKeySequence(QStringLiteral("Ctrl+Shift+L")));
    registry->registerCommand(QStringLiteral("file.send_via_lanchat"), tr("通过廉勤通发送"),
                              [this]() {
                                  PaneController *pane = activePaneController();
                                  if (!pane || !m_lanchatSend) {
                                      return;
                                  }
                                  QString error;
                                  if (!m_lanchatSend->sendPaths(pane->selectedPaths(), &error)
                                      && !error.isEmpty()) {
                                      qWarning().noquote() << error;
                                  }
                              });
}

} // namespace commands
} // namespace miaolan
