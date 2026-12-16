#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/QuickSearchController.h"
#include "commands/RemoteController.h"
#include "commands/SearchPresetController.h"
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
                       commands::SearchPresetController *searchPresets,
                       commands::FindToolsController *findTools,
                       commands::AppearanceController *appearance,
                       commands::IntegrationController *integration,
                       commands::ShortcutController *shortcuts,
                       commands::ToolbarController *toolbarCustom,
                       commands::LayoutController *layouts,
                       commands::SendToController *sendTo,
                       commands::GlobalHotkeyController *globalHotkey,
                       commands::FileTypeController *fileTypes,
                       commands::ScriptController *script, commands::SyncController *sync,
                       commands::RemoteController *remote, QWidget *parent)
    : QMainWindow(parent),
      m_workspace(workspace),
      m_commands(commands),
      m_quickSearch(quickSearch),
      m_searchPresets(searchPresets),
      m_findTools(findTools),
      m_appearance(appearance),
      m_integration(integration),
      m_shortcuts(shortcuts),
      m_toolbarCustom(toolbarCustom),
      m_layouts(layouts),
      m_sendTo(sendTo),
      m_globalHotkey(globalHotkey),
      m_fileTypes(fileTypes),
      m_script(script),
      m_sync(sync),
      m_remote(remote)
{
    setWindowTitle(tr("秒览"));
    resize(1200, 760);
    m_commands->registerCommand(QStringLiteral("app.find"), tr("快速检索"),
                                [this]() { enterSearchPage(); },
                                QKeySequence(QStringLiteral("Ctrl+Shift+F")));
    m_commands->registerCommand(QStringLiteral("app.task_queue"), tr("任务队列…"),
                                [this]() { openTaskQueueDialog(); });
    m_commands->registerCommand(QStringLiteral("search.in_folder"), tr("在当前文件夹中搜索"),
                                [this]() { searchInCurrentFolder(); });
    m_commands->registerCommand(QStringLiteral("layout.save"), tr("另存当前布局…"),
                                [this]() { saveLayoutPrompt(); });
    m_commands->registerCommand(QStringLiteral("layout.manage"), tr("管理布局…"),
                                [this]() { openLayoutManager(); });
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
    fileMenu->addAction(bindCommand(QStringLiteral("file.convert_images")));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("file.new_folder")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.new_file")));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("file.rename")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.batch_rename")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.extract_here")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.extract_to_folder")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.trash")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.delete")));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("file.properties")));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("nav.new_tab")));
    fileMenu->addAction(bindCommand(QStringLiteral("nav.close_tab")));
    fileMenu->addSeparator();
    QAction *quitAction = fileMenu->addAction(tr("退出(&Q)"));
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu *editMenu = menuBar()->addMenu(tr("编辑(&E)"));
    editMenu->addAction(bindCommand(QStringLiteral("file.undo")));
    editMenu->addSeparator();
    editMenu->addAction(bindCommand(QStringLiteral("file.cut")));
    editMenu->addAction(bindCommand(QStringLiteral("file.copy")));
    editMenu->addAction(bindCommand(QStringLiteral("file.paste")));
    editMenu->addSeparator();
    editMenu->addAction(bindCommand(QStringLiteral("edit.select_all")));
    editMenu->addAction(bindCommand(QStringLiteral("edit.invert_selection")));
    editMenu->addAction(bindCommand(QStringLiteral("edit.select_pattern")));
    editMenu->addAction(bindCommand(QStringLiteral("edit.clear_selection")));

    QMenu *navMenu = menuBar()->addMenu(tr("导航(&N)"));
    navMenu->addAction(bindCommand(QStringLiteral("nav.back")));
    navMenu->addAction(bindCommand(QStringLiteral("nav.forward")));
    navMenu->addAction(bindCommand(QStringLiteral("nav.up")));
    navMenu->addAction(bindCommand(QStringLiteral("nav.refresh")));

    QMenu *viewMenu = menuBar()->addMenu(tr("视图(&V)"));
    viewMenu->addAction(bindCommand(QStringLiteral("view.mode.details")));
    viewMenu->addAction(bindCommand(QStringLiteral("view.mode.icons")));
    viewMenu->addSeparator();
    m_hiddenAction = bindCheckableCommand(QStringLiteral("view.toggle_hidden"));
    m_treeAction = bindCheckableCommand(QStringLiteral("view.toggle_tree"));
    m_dualAction = bindCheckableCommand(QStringLiteral("pane.toggle_dual"));
    m_previewAction = bindCheckableCommand(QStringLiteral("view.toggle_preview"));
    viewMenu->addAction(m_hiddenAction);
    viewMenu->addAction(m_treeAction);
    viewMenu->addAction(m_dualAction);
    viewMenu->addAction(m_previewAction);
    registerAppearanceMenu(viewMenu);
    registerLayoutMenu(viewMenu);

    QMenu *searchMenu = menuBar()->addMenu(tr("查找(&S)"));
    searchMenu->addAction(bindCommand(QStringLiteral("app.find")));
    searchMenu->addAction(bindCommand(QStringLiteral("search.in_folder")));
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

    m_searchPage = new QuickSearchPanel(m_quickSearch, m_searchPresets, m_stack);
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
