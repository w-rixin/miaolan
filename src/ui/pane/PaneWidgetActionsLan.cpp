#include "ui/pane/PaneWidget.h"

#include "commands/LanController.h"
#include "commands/PaneController.h"
#include "domain/LanModels.h"
#include "domain/ViewTypes.h"
#include "ui/MenuIcons.h"

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QMessageBox>

namespace miaolan {
namespace ui {

// 右键「发送到 →」：动态列出在线设备，点击即把当前选中的本地路径入队发送。
// 无在线设备时给出占位项，点击可切到传输视图查看发现状态。
void PaneWidget::appendLanSendToMenu(QMenu *menu, const QStringList &paths)
{
    if (!menu || !m_lanController || paths.isEmpty()) {
        return;
    }
    QMenu *sendMenu = menu->addMenu(MenuIcons::forCommand(QStringLiteral("lan.send_to_peer")),
                                    tr("发送到 →"));
    const QVector<domain::LanPeer> peers = m_lanController->peers();
    int online = 0;
    for (const domain::LanPeer &peer : peers) {
        if (!peer.online) {
            continue;
        }
        ++online;
        QAction *action = sendMenu->addAction(
            QIcon::fromTheme(QStringLiteral("network-workgroup")),
            tr("%1  (%2)").arg(peer.name, peer.address));
        const QString peerId = peer.deviceId;
        const QStringList selected = paths;
        connect(action, &QAction::triggered, this, [this, peerId, selected]() {
            QString error;
            const int count = m_lanController->sendFiles(peerId, selected, &error);
            if (count <= 0) {
                QMessageBox::warning(this, tr("发送到局域网"),
                                     error.isEmpty() ? tr("发送失败") : error);
            }
        });
    }
    if (online == 0) {
        QAction *placeholder = sendMenu->addAction(tr("（暂无在线设备）"));
        placeholder->setEnabled(false);
        sendMenu->addSeparator();
        QAction *viewAction = sendMenu->addAction(tr("查看传输视图…"));
        connect(viewAction, &QAction::triggered, this, [this]() {
            if (commands::PaneController *ctrl = controller()) {
                ctrl->setViewMode(domain::ViewMode::Transfer);
            }
        });
    }
}

} // namespace ui
} // namespace miaolan
