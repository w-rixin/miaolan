#include "ui/mainwindow/MainWindow.h"

#include "commands/PaneController.h"
#include "commands/RemoteController.h"
#include "domain/RemoteModels.h"

#include <QInputDialog>
#include <QMessageBox>
#include <QStringList>

namespace miaolan {
namespace ui {

void MainWindow::openRemoteInPane()
{
    commands::PaneController *pane = activePane();
    if (!pane || !m_remote) {
        return;
    }
    const QList<domain::RemoteConnection> connections = m_remote->connections();
    if (connections.isEmpty()) {
        QMessageBox::information(this, tr("在面板中打开远程"),
                                 tr("尚未配置远程连接，请先通过「工具 → 远程连接…」添加连接。"));
        return;
    }
    QStringList names;
    names.reserve(connections.size());
    for (const domain::RemoteConnection &connection : connections) {
        const QString user =
            connection.username.isEmpty() ? tr("匿名") : connection.username;
        names.append(
            QStringLiteral("%1（%2@%3）").arg(connection.name, user, connection.host));
    }
    bool accepted = false;
    const QString picked = QInputDialog::getItem(this, tr("在面板中打开远程"), tr("选择连接："),
                                                 names, 0, false, &accepted);
    if (!accepted) {
        return;
    }
    const int index = names.indexOf(picked);
    if (index < 0 || index >= connections.size()) {
        return;
    }
    const domain::RemoteConnection &connection = connections.at(index);
    pane->openRemote(connection.id, connection.remotePath.isEmpty()
                                         ? QStringLiteral("/")
                                         : connection.remotePath);
}

} // namespace ui
} // namespace miaolan
