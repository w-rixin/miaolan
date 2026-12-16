#include "ui/mainwindow/MainWindow.h"

#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "ui/mainwindow/TitleBar.h"
#include "ui/sidebar/SidebarWidget.h"
#include "ui/tree/FolderTreeWidget.h"

#include <QMenuBar>
#include <QResizeEvent>
#include <QSizeGrip>
#include <QSplitter>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

void MainWindow::buildTitleBar()
{
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    m_titleBar = new TitleBar(this);
    setMenuWidget(m_titleBar);
    m_menuBar = m_titleBar->menuBar();
    m_sizeGrip = new QSizeGrip(this);
    m_sizeGrip->setFixedSize(14, 14);
    m_sizeGrip->raise();
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_sizeGrip) {
        m_sizeGrip->move(width() - m_sizeGrip->width(), height() - m_sizeGrip->height());
        m_sizeGrip->raise();
    }
}

QWidget *MainWindow::createNavigationPanel(QSplitter *parent)
{
    auto *panel = new QWidget(parent);
    panel->setObjectName(QStringLiteral("navigationPanel"));
    panel->setMinimumWidth(150);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_sidebar = new SidebarWidget(panel);
    m_sidebar->setPlaces(m_workspace->places());
    m_sidebar->setMinimumWidth(150);
    m_sidebar->setMaximumHeight(230);
    layout->addWidget(m_sidebar, 0);

    m_sharedTree = new FolderTreeWidget(m_workspace->treeController(), panel);
    m_sharedTree->setObjectName(QStringLiteral("sharedFolderTree"));
    m_sharedTree->setVisible(false);
    layout->addWidget(m_sharedTree, 1);
    return panel;
}

void MainWindow::syncSharedTree()
{
    if (!m_sharedTree || !m_workspace) {
        return;
    }
    commands::PaneController *active = activePane();
    if (!active) {
        return;
    }
    const bool visible = active->state().treeVisible && !active->isRemoteTab();
    m_sharedTree->setVisible(visible);
    if (visible) {
        m_sharedTree->setCurrentPath(active->currentTab().path);
    }
}

} // namespace ui
} // namespace miaolan
