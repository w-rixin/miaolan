#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/LanController.h"
#include "commands/PaneController.h"
#include "domain/ViewTypes.h"
#include "ui/fileview/FileView.h"
#include "ui/pane/PaneWidget.h"

#include <QKeySequence>

namespace miaolan {
namespace ui {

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
}

} // namespace ui
} // namespace miaolan
