#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/QuickSearchController.h"
#include "commands/WorkspaceController.h"
#include "ui/pane/PaneWidget.h"
#include "ui/quicksearch/QuickSearchPanel.h"
#include "ui/sidebar/SidebarWidget.h"

#include <QAction>
#include <QKeySequence>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

MainWindow::MainWindow(commands::WorkspaceController *workspace,
                       commands::CommandRegistry *commands,
                       commands::QuickSearchController *quickSearch,
                       commands::FindToolsController *findTools,
                       commands::AppearanceController *appearance,
                       commands::IntegrationController *integration, QWidget *parent)
    : QMainWindow(parent),
      m_workspace(workspace),
      m_commands(commands),
      m_quickSearch(quickSearch),
      m_findTools(findTools),
      m_appearance(appearance),
      m_integration(integration)
{
    setWindowTitle(tr("秒览"));
    resize(1200, 760);
    m_commands->registerCommand(QStringLiteral("app.find"), tr("快速检索"),
                                [this]() { enterSearchPage(); });
    registerFileCommands();
    buildUi();
    connectSignals();
    if (m_rightPane) {
        m_rightPane->setVisible(m_workspace->dualPane());
    }
    onActivePaneChanged(m_workspace->activePane());
    syncCommandStates();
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
    fileMenu->addAction(bindCommand(QStringLiteral("file.open")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.open_with")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.view_image")));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("file.new_folder"),
                                    QKeySequence(QStringLiteral("Ctrl+Shift+N"))));
    fileMenu->addAction(bindCommand(QStringLiteral("file.new_file")));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("file.rename"),
                                    QKeySequence(QStringLiteral("F2"))));
    fileMenu->addAction(bindCommand(QStringLiteral("file.batch_rename")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.extract_here")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.extract_to_folder")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.trash"),
                                    QKeySequence(QStringLiteral("Delete"))));
    fileMenu->addAction(bindCommand(QStringLiteral("file.delete"),
                                    QKeySequence(QStringLiteral("Shift+Delete"))));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("file.properties"),
                                    QKeySequence(QStringLiteral("Alt+Return"))));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("nav.new_tab"),
                                    QKeySequence(QStringLiteral("Ctrl+T"))));
    fileMenu->addAction(bindCommand(QStringLiteral("nav.close_tab"),
                                    QKeySequence(QStringLiteral("Ctrl+W"))));
    fileMenu->addSeparator();
    QAction *quitAction = fileMenu->addAction(tr("退出(&Q)"));
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu *editMenu = menuBar()->addMenu(tr("编辑(&E)"));
    editMenu->addAction(bindCommand(QStringLiteral("file.undo"),
                                    QKeySequence(QStringLiteral("Ctrl+Z"))));
    editMenu->addSeparator();
    editMenu->addAction(bindCommand(QStringLiteral("file.cut"),
                                    QKeySequence(QStringLiteral("Ctrl+X"))));
    editMenu->addAction(bindCommand(QStringLiteral("file.copy"),
                                    QKeySequence(QStringLiteral("Ctrl+C"))));
    editMenu->addAction(bindCommand(QStringLiteral("file.paste"),
                                    QKeySequence(QStringLiteral("Ctrl+V"))));
    editMenu->addSeparator();
    editMenu->addAction(bindCommand(QStringLiteral("edit.select_all"),
                                    QKeySequence(QStringLiteral("Ctrl+A"))));
    editMenu->addAction(bindCommand(QStringLiteral("edit.invert_selection"),
                                    QKeySequence(QStringLiteral("Ctrl+Shift+I"))));
    editMenu->addAction(bindCommand(QStringLiteral("edit.select_pattern")));
    editMenu->addAction(bindCommand(QStringLiteral("edit.clear_selection")));

    QMenu *navMenu = menuBar()->addMenu(tr("导航(&N)"));
    navMenu->addAction(bindCommand(QStringLiteral("nav.back"),
                                   QKeySequence(QStringLiteral("Alt+Left"))));
    navMenu->addAction(bindCommand(QStringLiteral("nav.forward"),
                                   QKeySequence(QStringLiteral("Alt+Right"))));
    navMenu->addAction(bindCommand(QStringLiteral("nav.up"),
                                   QKeySequence(QStringLiteral("Alt+Up"))));
    navMenu->addAction(bindCommand(QStringLiteral("nav.refresh"),
                                   QKeySequence(QStringLiteral("F5"))));

    QMenu *viewMenu = menuBar()->addMenu(tr("视图(&V)"));
    viewMenu->addAction(bindCommand(QStringLiteral("view.mode.details"),
                                    QKeySequence(QStringLiteral("Ctrl+1"))));
    viewMenu->addAction(bindCommand(QStringLiteral("view.mode.icons"),
                                    QKeySequence(QStringLiteral("Ctrl+2"))));
    viewMenu->addSeparator();
    m_hiddenAction = bindCheckableCommand(QStringLiteral("view.toggle_hidden"),
                                          QKeySequence(QStringLiteral("Ctrl+H")));
    m_treeAction = bindCheckableCommand(QStringLiteral("view.toggle_tree"));
    m_dualAction = bindCheckableCommand(QStringLiteral("pane.toggle_dual"));
    m_previewAction = bindCheckableCommand(QStringLiteral("view.toggle_preview"),
                                           QKeySequence(QStringLiteral("Ctrl+P")));
    viewMenu->addAction(m_hiddenAction);
    viewMenu->addAction(m_treeAction);
    viewMenu->addAction(m_dualAction);
    viewMenu->addAction(m_previewAction);
    registerAppearanceMenu(viewMenu);

    QMenu *searchMenu = menuBar()->addMenu(tr("查找(&S)"));
    searchMenu->addAction(bindCommand(QStringLiteral("app.find"),
                                      QKeySequence(QStringLiteral("Ctrl+Shift+F"))));
    registerFindToolsMenu(searchMenu);
    searchMenu->addSeparator();
    QAction *indexSettingsAction = searchMenu->addAction(tr("索引设置…"));
    connect(indexSettingsAction, &QAction::triggered, this, [this]() {
        if (m_searchPage) {
            m_searchPage->showIndexSettings();
        }
    });
    QAction *rescanAction = searchMenu->addAction(tr("重新扫描索引"));
    connect(rescanAction, &QAction::triggered, this, [this]() {
        if (m_quickSearch) {
            m_quickSearch->rescan();
        }
    });

    registerToolsMenu();

    QMenu *helpMenu = menuBar()->addMenu(tr("帮助(&H)"));
    QAction *aboutAction = helpMenu->addAction(tr("关于秒览(&A)"));
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::buildToolBar()
{
    QToolBar *toolBar = addToolBar(tr("主工具栏"));
    toolBar->setObjectName(QStringLiteral("mainToolBar"));
    toolBar->setMovable(false);
    toolBar->addAction(bindCommand(QStringLiteral("nav.back")));
    toolBar->addAction(bindCommand(QStringLiteral("nav.forward")));
    toolBar->addAction(bindCommand(QStringLiteral("nav.up")));
    toolBar->addAction(bindCommand(QStringLiteral("nav.refresh")));
    toolBar->addSeparator();
    toolBar->addAction(bindCommand(QStringLiteral("nav.new_tab")));
    toolBar->addAction(bindCommand(QStringLiteral("app.find")));
    toolBar->addSeparator();
    toolBar->addAction(m_dualAction);
    toolBar->addAction(m_treeAction);
    toolBar->addAction(m_hiddenAction);
}

void MainWindow::buildCentral()
{
    auto *central = new QWidget(this);
    auto *centralLayout = new QHBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    auto *outerSplitter = new QSplitter(Qt::Horizontal, central);
    outerSplitter->setChildrenCollapsible(false);
    m_sidebar = new SidebarWidget(outerSplitter);
    m_sidebar->setPlaces(m_workspace->places());
    m_sidebar->setMinimumWidth(150);
    outerSplitter->addWidget(m_sidebar);

    m_stack = new QStackedWidget(outerSplitter);

    m_browsePage = new QWidget(m_stack);
    auto *browseLayout = new QVBoxLayout(m_browsePage);
    browseLayout->setContentsMargins(0, 0, 0, 0);
    browseLayout->setSpacing(0);

    m_paneSplitter = new QSplitter(Qt::Horizontal, m_browsePage);
    m_paneSplitter->setChildrenCollapsible(false);
    m_leftPane = new PaneWidget(m_workspace, 0, m_paneSplitter);
    m_rightPane = new PaneWidget(m_workspace, 1, m_paneSplitter);
    m_paneSplitter->addWidget(m_leftPane);
    m_paneSplitter->addWidget(m_rightPane);
    QList<int> sizes = m_workspace->splitterSizes();
    if (sizes.size() != 2) {
        sizes = QList<int>{600, 600};
    }
    m_paneSplitter->setSizes(sizes);
    browseLayout->addWidget(m_paneSplitter);
    m_stack->addWidget(m_browsePage);

    m_searchPage = new QuickSearchPanel(m_quickSearch, m_stack);
    m_stack->addWidget(m_searchPage);

    outerSplitter->addWidget(m_stack);
    outerSplitter->setStretchFactor(1, 1);
    outerSplitter->setSizes(QList<int>{180, 1020});
    centralLayout->addWidget(outerSplitter);
    setCentralWidget(central);
}

void MainWindow::buildStatusBar()
{
    m_statusLabel = new QLabel(tr("就绪"), this);
    statusBar()->addWidget(m_statusLabel, 1);
    auto *versionLabel =
        new QLabel(tr("秒览 %1").arg(QCoreApplication::applicationVersion()), this);
    statusBar()->addPermanentWidget(versionLabel);
}

} // namespace ui
} // namespace miaolan
