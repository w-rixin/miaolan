#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/LanController.h"
#include "commands/PaneController.h"
#include "domain/ViewTypes.h"
#include "ui/dialogs/LanSettingsDialog.h"
#include "ui/fileview/FileView.h"
#include "ui/mainwindow/FlatMenuBar.h"
#include "ui/pane/PaneWidget.h"

#include <QAction>
#include <QDesktopServices>
#include <QKeySequence>
#include <QMenu>
#include <QUrl>

namespace miaolan {
namespace ui {

void MainWindow::addLanSettingsAction()
{
    if (!m_menuBar) {
        return;
    }
    // 工具菜单由 registerToolsMenu 建立，平铺菜单栏的按钮可直接按标题找回其 QMenu。
    const QList<QMenu *> menus = m_menuBar->findChildren<QMenu *>();
    for (QMenu *menu : menus) {
        if (menu->title() != tr("工具(T)")) {
            continue;
        }
        QAction *action = menu->addAction(tr("局域网快传设置…"));
        action->setToolTip(tr("设置设备昵称、接收目录、自动接收、通知与并发数"));
        connect(action, &QAction::triggered, this, &MainWindow::openLanSettings);
        return;
    }
}

void MainWindow::openLanSettings()
{
    if (!m_lan) {
        return;
    }
    LanSettingsDialog dialog(m_lan, this);
    dialog.exec();
}

void MainWindow::setLanController(commands::LanController *controller)
{
    m_lan = controller;
    if (!controller) {
        return;
    }
    if (m_leftPane) {
        m_leftPane->setLanController(controller);
        connect(m_leftPane->fileView(), &FileView::lanNotify, this,
                [this](const QString &text) { showToast(text); });
    }
    if (m_rightPane) {
        m_rightPane->setLanController(controller);
        connect(m_rightPane->fileView(), &FileView::lanNotify, this,
                [this](const QString &text) { showToast(text); });
    }
    connect(controller, &commands::LanController::fileReceived, this,
            [this](const QString &path, const QString &peerName) {
                if (!m_lan || !m_lan->notify()) {
                    return;
                }
                showToast(tr("收到 %1 的文件：%2").arg(peerName, path));
            });
    connect(controller, &commands::LanController::errorOccurred, this,
            [this](const QString &text) { showToast(text); });
    if (!m_commands->hasCommand(QStringLiteral("lan.toggle_transfer_view"))) {
        m_commands->registerCommand(
            QStringLiteral("lan.toggle_transfer_view"), tr("传输面板"),
            [this]() {
                commands::PaneController *pane = activePane();
                if (!pane) {
                    return;
                }
                const domain::ViewMode current = pane->currentTab().viewMode;
                const domain::ViewMode target = current == domain::ViewMode::Transfer
                                                     ? domain::ViewMode::Details
                                                     : domain::ViewMode::Transfer;
                pane->setViewMode(target);
            },
            QKeySequence(QStringLiteral("Ctrl+4")));
    }
    if (!m_commands->hasCommand(QStringLiteral("lan.open_inbox"))) {
        m_commands->registerCommand(QStringLiteral("lan.open_inbox"), tr("打开接收箱"), [this]() {
            if (!m_lan) {
                return;
            }
            QDesktopServices::openUrl(QUrl::fromLocalFile(m_lan->inboxDir()));
        });
    }
    if (!m_commands->hasCommand(QStringLiteral("lan.cancel_transfer"))) {
        m_commands->registerCommand(QStringLiteral("lan.cancel_transfer"), tr("取消全部传输"),
                                    [this]() {
                                        if (m_lan) {
                                            m_lan->cancelAll();
                                        }
                                    });
    }
}

} // namespace ui
} // namespace miaolan
