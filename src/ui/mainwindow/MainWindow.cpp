#include "ui/mainwindow/MainWindow.h"

#include "ui/pane/PaneWidget.h"

#include <QAction>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>

namespace miaolan {
namespace ui {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("秒览"));
    resize(1200, 760);
    buildUi();
}

void MainWindow::buildUi()
{
    buildMenus();
    buildToolBar();
    buildCentral();
    buildStatusBar();
}

void MainWindow::buildMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(tr("文件(&F)"));
    QAction *newTabAction = fileMenu->addAction(tr("新标签页(&T)"));
    newTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+T")));
    newTabAction->setEnabled(false); // M1 接入
    fileMenu->addSeparator();
    QAction *quitAction = fileMenu->addAction(tr("退出(&Q)"));
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu *viewMenu = menuBar()->addMenu(tr("视图(&V)"));
    QAction *dualAction = viewMenu->addAction(tr("双栏"));
    dualAction->setCheckable(true);
    dualAction->setChecked(true);
    dualAction->setEnabled(false); // M1 接入

    QMenu *helpMenu = menuBar()->addMenu(tr("帮助(&H)"));
    QAction *aboutAction = helpMenu->addAction(tr("关于秒览(&A)"));
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::buildToolBar()
{
    QToolBar *toolBar = addToolBar(tr("主工具栏"));
    toolBar->setObjectName(QStringLiteral("mainToolBar"));
    toolBar->setMovable(false);

    // M0 占位：导航与检索按钮先展示，M1/M4 接入具体命令
    auto addPlaceholder = [this, toolBar](QStyle::StandardPixmap pixmap, const QString &text) {
        QAction *action = toolBar->addAction(style()->standardIcon(pixmap), text);
        action->setEnabled(false);
        return action;
    };
    addPlaceholder(QStyle::SP_ArrowBack, tr("后退"));
    addPlaceholder(QStyle::SP_ArrowForward, tr("前进"));
    addPlaceholder(QStyle::SP_ArrowUp, tr("上一级"));
    addPlaceholder(QStyle::SP_BrowserReload, tr("刷新"));
    toolBar->addSeparator();
    addPlaceholder(QStyle::SP_FileDialogContentsView, tr("快速检索"));
}

void MainWindow::buildCentral()
{
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    m_leftPane = new PaneWidget(splitter);
    m_rightPane = new PaneWidget(splitter);
    splitter->addWidget(m_leftPane);
    splitter->addWidget(m_rightPane);
    splitter->setSizes(QList<int>{600, 600});
    setCentralWidget(splitter);
}

void MainWindow::buildStatusBar()
{
    m_statusLabel = new QLabel(tr("就绪"), this);
    statusBar()->addWidget(m_statusLabel, 1);

    auto *versionLabel =
        new QLabel(tr("秒览 %1").arg(QCoreApplication::applicationVersion()), this);
    statusBar()->addPermanentWidget(versionLabel);
}

void MainWindow::restoreWindowState(const QByteArray &geometry)
{
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
}

void MainWindow::openLocations(const QStringList &paths)
{
    if (paths.isEmpty()) {
        return;
    }
    m_leftPane->setLocationText(paths.at(0));
    if (paths.size() > 1) {
        m_rightPane->setLocationText(paths.at(1));
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    emit windowStateChanged(saveGeometry());
    QMainWindow::closeEvent(event);
}

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, tr("关于秒览"),
        tr("<b>秒览</b> %1<br>银河麒麟双栏文件管理器。<br>当前为 M0 工程底座。")
            .arg(QCoreApplication::applicationVersion()));
}

} // namespace ui
} // namespace miaolan
