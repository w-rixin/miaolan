#include "ui/mainwindow/MainWindow.h"

#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "ui/mainwindow/TitleBar.h"
#include "ui/sidebar/SidebarWidget.h"
#include "ui/widgets/ToastWidget.h"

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
    if (m_toast) {
        m_toast->reposition();
    }
}

SidebarWidget *MainWindow::createSidebar(QSplitter *parent)
{
    m_sidebar = new SidebarWidget(parent);
    m_sidebar->setMinimumWidth(150);
    m_sidebar->setDirectoryLister([this](const QString &path, int limit) {
        return m_workspace ? m_workspace->subdirectories(path, limit) : QStringList();
    });
    m_sidebar->setPlaces(m_workspace->places());
    return m_sidebar;
}

} // namespace ui
} // namespace miaolan
