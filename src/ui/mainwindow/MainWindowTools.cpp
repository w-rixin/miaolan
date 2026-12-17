#include "ui/mainwindow/MainWindow.h"
#include "ui/mainwindow/FlatMenuBar.h"

#include "commands/FileTypeController.h"
#include "commands/GlobalHotkeyController.h"
#include "commands/IntegrationController.h"
#include "commands/PaneController.h"
#include "commands/RemoteController.h"
#include "commands/ScriptController.h"
#include "commands/SendToController.h"
#include "commands/SyncController.h"
#include "commands/WorkspaceController.h"
#include "domain/SendToTarget.h"
#include "domain/TabState.h"
#include "ui/dialogs/FileTypeSettingsDialog.h"
#include "ui/dialogs/GlobalHotkeyDialog.h"
#include "ui/dialogs/RemoteDialog.h"
#include "ui/dialogs/ScriptDialog.h"
#include "ui/dialogs/SendTargetsDialog.h"
#include "ui/dialogs/SyncDialog.h"
#include "ui/dialogs/TaskQueueDialog.h"

#include <QAction>
#include <QFileDialog>
#include <QMenu>
#include <QMessageBox>
#include <QSignalBlocker>

namespace miaolan {
namespace ui {

void MainWindow::registerToolsMenu()
{
    QMenu *toolsMenu = m_menuBar->addMenu(tr("工具(&T)"));

    QAction *shortcutAction = toolsMenu->addAction(tr("快捷键设置…"));
    connect(shortcutAction, &QAction::triggered, this, &MainWindow::openShortcutSettings);
    QAction *queueAction = bindCommand(QStringLiteral("app.task_queue"));
    queueAction->setToolTip(tr("查看正在执行与排队中的文件操作任务，可暂停、继续或取消"));
    toolsMenu->addAction(queueAction);
    QAction *historyAction = bindCommand(QStringLiteral("app.operation_history"));
    historyAction->setToolTip(tr("查看已完成的文件操作记录，可重试失败的任务"));
    toolsMenu->addAction(historyAction);
    QAction *hotkeyAction = toolsMenu->addAction(tr("全局热键…"));
    hotkeyAction->setToolTip(tr("设置全局快捷键，在任意应用下按下即可唤起秒览"));
    connect(hotkeyAction, &QAction::triggered, this, &MainWindow::openGlobalHotkeyDialog);
    QAction *fileTypeAction = toolsMenu->addAction(tr("文件类型…"));
    connect(fileTypeAction, &QAction::triggered, this, &MainWindow::openFileTypeSettings);
    if (m_fileTypes) {
        connect(m_fileTypes, &commands::FileTypeController::rulesChanged, this,
                &MainWindow::refreshPanesForFileTypes);
    }
    QAction *scriptAction = toolsMenu->addAction(tr("运行脚本…"));
    scriptAction->setToolTip(tr("用 JavaScript 脚本调用命令（需以 MIAOLAN_ENABLE_SCRIPTING 编译启用）"));
    connect(scriptAction, &QAction::triggered, this, &MainWindow::openScriptDialog);
    QAction *syncAction = toolsMenu->addAction(tr("双栏同步…"));
    syncAction->setToolTip(tr("比较左右面板当前目录的差异，勾选后同步复制"));
    connect(syncAction, &QAction::triggered, this, &MainWindow::openSyncDialog);
    QAction *remoteAction = toolsMenu->addAction(tr("远程连接…"));
    remoteAction->setToolTip(tr("通过 FTP / FTPS / SFTP 浏览远程目录并下载或上传文件"));
    connect(remoteAction, &QAction::triggered, this, &MainWindow::openRemoteDialog);
    QAction *remotePaneAction = toolsMenu->addAction(tr("在面板中打开远程…"));
    remotePaneAction->setToolTip(
        tr("把当前面板切换到远程目录，可与另一面板本地目录对照并拖拽上传下载"));
    connect(remotePaneAction, &QAction::triggered, this, &MainWindow::openRemoteInPane);
    toolsMenu->addSeparator();

    m_sendToMenu = toolsMenu->addMenu(tr("发送到(&D)"));
    connect(m_sendToMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildSendToMenu);
    toolsMenu->addSeparator();

    m_defaultManagerAction = toolsMenu->addAction(tr("设为默认文件管理器"));
    m_defaultManagerAction->setCheckable(true);
    m_defaultManagerAction->setToolTip(tr("把「秒览」注册为打开文件夹的默认程序；取消勾选即撤销注册"));
    connect(m_defaultManagerAction, &QAction::triggered, this, [this](bool checked) {
        QString error;
        if (m_integration && m_integration->setDefaultFileManager(checked, &error)) {
            return;
        }
        QMessageBox::warning(this, tr("设置默认文件管理器失败"),
                             error.isEmpty() ? tr("无法写入 mimeapps.list") : error);
        syncToolsMenu();
    });
    toolsMenu->addSeparator();

    QAction *exportAction = toolsMenu->addAction(tr("导出配置…"));
    connect(exportAction, &QAction::triggered, this, [this]() {
        if (!m_integration) {
            return;
        }
        const QString path = QFileDialog::getSaveFileName(
            this, tr("导出配置"), QStringLiteral("miaolan-config.json"),
            tr("JSON 文件 (*.json)"));
        if (path.isEmpty()) {
            return;
        }
        QString error;
        if (m_integration->exportConfig(path, &error)) {
            QMessageBox::information(this, tr("导出配置"), tr("已导出到：%1").arg(path));
        } else {
            QMessageBox::warning(this, tr("导出配置失败"), error);
        }
    });

    QAction *importAction = toolsMenu->addAction(tr("导入配置…"));
    connect(importAction, &QAction::triggered, this, [this]() {
        if (!m_integration) {
            return;
        }
        const QString path = QFileDialog::getOpenFileName(this, tr("导入配置"), QString(),
                                                          tr("JSON 文件 (*.json)"));
        if (path.isEmpty()) {
            return;
        }
        QString error;
        if (m_integration->importConfig(path, &error)) {
            QMessageBox::information(this, tr("导入配置"),
                                     tr("配置已导入，重启秒览后生效。"));
        } else {
            QMessageBox::warning(this, tr("导入配置失败"), error);
        }
    });

    connect(toolsMenu, &QMenu::aboutToShow, this, &MainWindow::syncToolsMenu);
    syncToolsMenu();
}

void MainWindow::syncToolsMenu()
{
    if (!m_defaultManagerAction || !m_integration) {
        return;
    }
    const QSignalBlocker blocker(m_defaultManagerAction);
    m_defaultManagerAction->setChecked(m_integration->isDefaultFileManager());
}

void MainWindow::rebuildSendToMenu()
{
    if (!m_sendToMenu) {
        return;
    }
    m_sendToMenu->clear();
    const QList<domain::SendToTarget> targets =
        m_sendTo ? m_sendTo->targets() : QList<domain::SendToTarget>();
    if (targets.isEmpty()) {
        QAction *empty = m_sendToMenu->addAction(tr("（未配置发送目标）"));
        empty->setEnabled(false);
    } else {
        for (const domain::SendToTarget &target : targets) {
            QAction *action = m_sendToMenu->addAction(target.name);
            action->setToolTip(target.command);
            const QString id = target.id;
            connect(action, &QAction::triggered, this, [this, id]() { sendSelectionTo(id); });
        }
    }
    m_sendToMenu->addSeparator();
    QAction *manageAction = m_sendToMenu->addAction(tr("管理发送目标…"));
    connect(manageAction, &QAction::triggered, this, &MainWindow::openSendTargetsDialog);
}

void MainWindow::sendSelectionTo(const QString &id)
{
    if (!m_sendTo) {
        return;
    }
    QStringList paths;
    QString workingDir;
    commands::PaneController *pane = activePane();
    if (pane) {
        if (pane->isRemoteTab()) {
            QMessageBox::information(this, tr("发送失败"),
                                     tr("远程目录中的项目请先下载到本地后再发送。"));
            return;
        }
        paths = pane->selectedPaths();
        workingDir = pane->currentTab().path;
    }
    QString error;
    if (!m_sendTo->run(id, paths, workingDir, &error)) {
        QMessageBox::warning(this, tr("发送失败"),
                             error.isEmpty() ? tr("无法启动外部程序") : error);
    }
}

void MainWindow::openSendTargetsDialog()
{
    if (!m_sendTo) {
        return;
    }
    SendTargetsDialog dialog(m_sendTo, this);
    dialog.exec();
}

void MainWindow::openGlobalHotkeyDialog()
{
    if (!m_globalHotkey) {
        return;
    }
    GlobalHotkeyDialog dialog(m_globalHotkey, this);
    dialog.exec();
}

void MainWindow::openFileTypeSettings()
{
    if (!m_fileTypes) {
        return;
    }
    FileTypeSettingsDialog dialog(m_fileTypes, this);
    dialog.exec();
}

void MainWindow::openScriptDialog()
{
    if (!m_script) {
        return;
    }
    ScriptDialog dialog(m_script, this);
    dialog.exec();
}

void MainWindow::refreshPanesForFileTypes()
{
    if (!m_workspace) {
        return;
    }
    for (int index = 0; index < 2; ++index) {
        if (commands::PaneController *pane = m_workspace->pane(index)) {
            pane->refresh();
        }
    }
}

void MainWindow::bringToFront()
{
    if (isMinimized()) {
        showNormal();
    } else {
        show();
    }
    raise();
    activateWindow();
}


void MainWindow::openSyncDialog()
{
    if (!m_sync || !m_workspace) {
        return;
    }
    commands::PaneController *left = m_workspace->pane(0);
    commands::PaneController *right = m_workspace->pane(1);
    if (!m_workspace->dualPane() || !left || !right || left->currentTab().path.isEmpty()
        || right->currentTab().path.isEmpty()) {
        QMessageBox::information(this, tr("双栏同步"),
                                 tr("请先切换到双栏模式，并在左右面板各打开一个目录。"));
        return;
    }
    if (left->isRemoteTab() || right->isRemoteTab()) {
        QMessageBox::information(this, tr("双栏同步"), tr("双栏同步目前仅支持本地目录。"));
        return;
    }
    SyncDialog dialog(m_sync, left->currentTab().path, right->currentTab().path, this);
    dialog.exec();
}

void MainWindow::openTaskQueueDialog()
{
    commands::FileActions *actions = fileActions();
    if (!actions) {
        return;
    }
    if (!m_taskQueueDialog) {
        auto *dialog = new TaskQueueDialog(actions, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose, true);
        m_taskQueueDialog = dialog;
    }
    m_taskQueueDialog->show();
    m_taskQueueDialog->raise();
    m_taskQueueDialog->activateWindow();
}

void MainWindow::openRemoteDialog()
{
    if (!m_remote) {
        return;
    }
    QString localDir;
    if (commands::PaneController *pane = activePane()) {
        localDir = pane->currentTab().path;
    }
    if (localDir.isEmpty()) {
        localDir = commands::RemoteController::defaultDownloadDir();
    }
    RemoteDialog dialog(m_remote, localDir, this);
    dialog.exec();
    refreshPanesForFileTypes();
}

} // namespace ui
} // namespace miaolan
