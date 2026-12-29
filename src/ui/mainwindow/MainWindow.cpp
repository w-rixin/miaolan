#include "ui/mainwindow/MainWindow.h"

#include "ui/mainwindow/FlatMenuBar.h"
#include "commands/CommandRegistry.h"
#include "commands/QuickSearchController.h"
#include "commands/RemoteController.h"
#include "commands/SearchPresetController.h"
#include "commands/WorkspaceController.h"
#include "ui/UiMetrics.h"
#include "ui/pane/PaneWidget.h"
#include "ui/quicksearch/QuickSearchPanel.h"
#include "ui/sidebar/SidebarWidget.h"

#include <QAction>
#include <QKeySequence>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QScreen>
#include <QSplitter>
#include <QStackedWidget>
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
    // 初始尺寸按主屏可用区域钳制（小屏上固定 1200×760 会超出屏幕）
    const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
    resize(qMin(1200, qMax(640, avail.width() - 40)), qMin(760, qMax(480, avail.height() - 40)));
    m_commands->registerCommand(QStringLiteral("app.find"), tr("快速检索"),
                                [this]() { enterSearchPage(); },
                                QKeySequence(QStringLiteral("Ctrl+Shift+F")));
    m_commands->registerCommand(QStringLiteral("app.task_queue"), tr("任务队列…"),
                                [this]() { openTaskQueueDialog(); });
    m_commands->registerCommand(QStringLiteral("app.operation_history"), tr("操作历史…"),
                                [this]() { openOperationHistoryDialog(); });
    registerSessionCommand();
    registerExtraCommands();
    m_commands->registerCommand(QStringLiteral("search.in_folder"), tr("在当前文件夹中搜索"),
                                [this]() { searchInCurrentFolder(); });
    m_commands->registerCommand(QStringLiteral("layout.save"), tr("另存当前布局…"),
                                [this]() { saveLayoutPrompt(); });
    m_commands->registerCommand(QStringLiteral("layout.manage"), tr("管理布局…"),
                                [this]() { openLayoutManager(); });
    registerFileCommands();
    setWindowIcon(QIcon(QStringLiteral(":/icons/miaolan.svg")));
    buildTitleBar();
    buildUi();
    connectSignals();
    setupToast();
    if (m_rightPane) {
        m_rightPane->setVisible(m_workspace->dualPane());
    }
    onActivePaneChanged(m_workspace->activePane());
    syncCommandStates();
}
void MainWindow::buildUi()
{
    buildMenus();
    buildCentral();
}

void MainWindow::buildMenus()
{
    m_menuBar->setFixedHeight(kBarHeight);
    QMenu *fileMenu = m_menuBar->addMenu(tr("文件(&F)"));
    fileMenu->addAction(bindCommand(QStringLiteral("file.open")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.open_with")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.view_image")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.convert_images")));
    fileMenu->addSeparator();
    QMenu *newMenu = fileMenu->addMenu(tr("新建(&N)"));
    populateNewMenu(newMenu);
    fileMenu->addAction(bindCommand(QStringLiteral("file.rename")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.batch_rename")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.extract_here")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.extract_to_folder")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.archive_import")));
    QMenu *compressMenu = fileMenu->addMenu(tr("压缩(&C)"));
    compressMenu->addAction(bindCommand(QStringLiteral("file.compress")));
    compressMenu->addSeparator();
    compressMenu->addAction(bindCommand(QStringLiteral("file.compress_zip")));
    compressMenu->addAction(bindCommand(QStringLiteral("file.compress_targz")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.burn")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.trash")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.delete")));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("file.properties")));
    fileMenu->addAction(bindCommand(QStringLiteral("file.checksum")));
    fileMenu->addAction(bindCommand(QStringLiteral("tools.open_terminal")));
    fileMenu->addSeparator();
    fileMenu->addAction(bindCommand(QStringLiteral("nav.new_tab")));
    fileMenu->addAction(bindCommand(QStringLiteral("nav.close_tab")));
    fileMenu->addSeparator();
    QAction *quitAction = fileMenu->addAction(tr("退出(&Q)"));
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu *editMenu = m_menuBar->addMenu(tr("编辑(&E)"));
    editMenu->addAction(bindCommand(QStringLiteral("file.undo")));
    editMenu->addSeparator();
    editMenu->addAction(bindCommand(QStringLiteral("file.cut")));
    editMenu->addAction(bindCommand(QStringLiteral("file.copy")));
    editMenu->addAction(bindCommand(QStringLiteral("file.paste")));
    QMenu *copyAsMenu = editMenu->addMenu(tr("复制为(&C)"));
    copyAsMenu->addAction(bindCommand(QStringLiteral("edit.copy_path")));
    copyAsMenu->addAction(bindCommand(QStringLiteral("edit.copy_name")));
    copyAsMenu->addAction(bindCommand(QStringLiteral("edit.copy_base_name")));
    copyAsMenu->addAction(bindCommand(QStringLiteral("edit.copy_dir_path")));
    editMenu->addSeparator();
    editMenu->addAction(bindCommand(QStringLiteral("edit.select_all")));
    editMenu->addAction(bindCommand(QStringLiteral("edit.invert_selection")));
    editMenu->addAction(bindCommand(QStringLiteral("edit.select_pattern")));
    editMenu->addAction(bindCommand(QStringLiteral("edit.select_same_type")));
    editMenu->addAction(bindCommand(QStringLiteral("edit.clear_selection")));

    QMenu *navMenu = m_menuBar->addMenu(tr("导航(&N)"));
    navMenu->addAction(bindCommand(QStringLiteral("nav.back")));
    navMenu->addAction(bindCommand(QStringLiteral("nav.forward")));
    navMenu->addAction(bindCommand(QStringLiteral("nav.up")));
    navMenu->addAction(bindCommand(QStringLiteral("nav.refresh")));

    QMenu *viewMenu = m_menuBar->addMenu(tr("视图(&V)"));
    viewMenu->addAction(bindCommand(QStringLiteral("view.mode.details")));
    viewMenu->addAction(bindCommand(QStringLiteral("view.mode.icons")));
    viewMenu->addAction(bindCommand(QStringLiteral("view.mode.columns")));
    viewMenu->addSeparator();
    m_hiddenAction = bindCheckableCommand(QStringLiteral("view.toggle_hidden"));
    m_dualAction = bindCheckableCommand(QStringLiteral("pane.toggle_dual"));
    m_previewAction = bindCheckableCommand(QStringLiteral("view.toggle_preview"));
    viewMenu->addAction(m_hiddenAction);
    viewMenu->addAction(m_dualAction);
    viewMenu->addAction(m_previewAction);
    m_restoreSessionAction = bindCheckableCommand(QStringLiteral("app.restore_session"));
    viewMenu->addAction(m_restoreSessionAction);
    viewMenu->addAction(bindCheckableCommand(QStringLiteral("view.link_browse")));
    registerAppearanceMenu(viewMenu);
    registerDensityMenu(viewMenu);
    registerLayoutMenu(viewMenu);

    QMenu *searchMenu = m_menuBar->addMenu(tr("查找(&S)"));
    searchMenu->addAction(bindCommand(QStringLiteral("edit.focus_filter")));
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

    registerMenuBarCorner();
    registerToolsMenu();
    addExtraToolActions();

    QMenu *helpMenu = m_menuBar->addMenu(tr("帮助(&H)"));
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
    outerSplitter->addWidget(createSidebar(outerSplitter));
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
    outerSplitter->setHandleWidth(1);
    outerSplitter->setStyleSheet(QStringLiteral("QSplitter::handle { background-color: %1; }")
                                     .arg(separatorColorName(palette())));
    outerSplitter->setSizes(QList<int>{180, 1020});
    centralLayout->addWidget(outerSplitter);
    setCentralWidget(central);
}

} // namespace ui
} // namespace miaolan
