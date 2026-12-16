#include "ui/mainwindow/MainWindow.h"

#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "ui/mainwindow/TitleBar.h"
#include "ui/sidebar/SidebarWidget.h"
#include "ui/tree/FolderTreeWidget.h"

#include <QList>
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

SidebarWidget *MainWindow::createSidebar(QSplitter *parent)
{
    m_sidebar = new SidebarWidget(parent);
    m_sidebar->setPlaces(m_workspace->places());
    m_sidebar->setMinimumWidth(150);
    return m_sidebar;
}

FolderTreeWidget *MainWindow::createSharedTree(QSplitter *parent)
{
    m_sharedTree = new FolderTreeWidget(m_workspace->treeController(), parent);
    m_sharedTree->setObjectName(QStringLiteral("sharedFolderTree"));
    m_sharedTree->setMinimumWidth(150);
    m_sharedTree->setVisible(false);
    return m_sharedTree;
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
    const bool wasVisible = m_sharedTree->isVisible();
    m_sharedTree->setVisible(visible);
    if (!visible) {
        return;
    }
    if (!wasVisible && m_outerSplitter) {
        const QList<int> sizes = m_outerSplitter->sizes();
        const int sidebar = sizes.size() > 0 && sizes.at(0) > 100 ? sizes.at(0) : 180;
        const int treeWidth = sizes.size() > 1 ? sizes.at(1) : 0;
        if (treeWidth < 100) {
            const int total = qMax(520, m_outerSplitter->width());
            const int tree = 220;
            m_outerSplitter->setSizes(QList<int>{sidebar, tree, qMax(220, total - sidebar - tree)});
        }
    }
    m_sharedTree->setCurrentPath(active->currentTab().path);
}

} // namespace ui
} // namespace miaolan
