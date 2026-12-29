#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QKeySequence>
#include <QMainWindow>
#include <QPointer>
#include <QStringList>

class QAction;
class QActionGroup;
class QDialog;
class QEvent;
class QResizeEvent;
class QShowEvent;
class QLabel; class QShortcut; class QSizeGrip;
class QMenu;
class QSplitter;
class QStackedWidget;
class QToolBar;

namespace miaolan {
namespace commands {
class AppearanceController;
class CommandRegistry;
class DiffController;
class FileActions;
class FindToolsController;
class FileTypeController;
class GlobalHotkeyController;
class IntegrationController;
class LayoutController;
class PaneController;
class QuickSearchController;
class ScriptController;
class RemoteController;
class SearchPresetController;
class SendToController;
class ShortcutController;
class SyncController;
class ToolbarController;
class TrashController;
class WorkspaceController;
}

namespace ui {

class FlatMenuBar;
class PaneWidget;
class QuickSearchPanel;
class SidebarWidget;
class TitleBar;
class ToastWidget;

// 主窗口只做框架装配：菜单、工具栏、状态栏、侧栏 + 浏览/检索页容器。
// 上限 250 行（scripts/check-source-limits.py 强制），业务逻辑不放这里。
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(commands::WorkspaceController *workspace, commands::CommandRegistry *commands,
               commands::QuickSearchController *quickSearch,
               commands::SearchPresetController *searchPresets,
               commands::FindToolsController *findTools,
               commands::AppearanceController *appearance,
               commands::IntegrationController *integration,
               commands::ShortcutController *shortcuts,
               commands::ToolbarController *toolbarCustom,
               commands::LayoutController *layouts, commands::SendToController *sendTo,
               commands::GlobalHotkeyController *globalHotkey,
               commands::FileTypeController *fileTypes, commands::ScriptController *script,
               commands::SyncController *sync, commands::RemoteController *remote,
               QWidget *parent = nullptr);

    // 唤起到前台：最小化则还原，隐藏则显示，并置前激活。
    void bringToFront();
    void restoreWindowState(const QByteArray &geometry);
    void openLocations(const QStringList &paths);

signals:
    void windowStateChanged(const QByteArray &geometry);

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void showAbout();
    void syncCommandStates();
    void onActivePaneChanged(int index);
    void onFocusChanged(QWidget *oldWidget, QWidget *nowWidget);
    void onTabDroppedToOtherPane(const QString &path, const QPoint &globalPos);
    void enterSearchPage();
    void leaveSearchPage();

private:
    // 同一命令 ID 复用同一个 QAction（菜单/工具栏共享），快捷键取自命令注册表。
    QAction *bindCommand(const QString &id);
    QAction *bindCheckableCommand(const QString &id);
    void buildUi();
    void buildTitleBar();
    SidebarWidget *createSidebar(QSplitter *parent);
    void buildMenus();
    void buildToolBar();
    void rebuildToolBar();
    void openShortcutSettings();
    void openToolbarSettings();
    void buildCentral();
    void connectSignals();
    void setupToast();
    void showToast(const QString &text);
    // 在指定面板目录（或选中文件夹）打开系统终端；默认当前活动面板目录。
    void openTerminalAt(const QString &directory);
    void openTerminalAction();

    commands::PaneController *activePane() const;
    PaneWidget *activePaneWidget() const;
    commands::FileActions *fileActions() const;
    QStringList selectedPathsOrWarn();
    bool ensureWritableLocation();
    // 压缩包内编辑：当前面板为压缩包伪路径时接管对应动作，返回是否已处理。
    bool tryArchiveNewFolder();
    bool tryArchiveNewFile(int kind); // kind<0 表示空白文件，否则为 NewDocKind
    bool tryArchiveRename();
    bool tryArchiveDelete(bool permanent);
    bool tryArchivePaste();
    bool tryArchiveImport();
    void registerArchiveImportCommand();
    void registerFileCommands();
    void registerFindToolsMenu(QMenu *searchMenu);
    void registerAppearanceMenu(QMenu *viewMenu);
    void registerDensityMenu(QMenu *viewMenu); void applyViewDensity();
    void connectDensitySignals();
    void registerMenuBarCorner();
    void syncAppearanceMenu();
    void registerLayoutMenu(QMenu *viewMenu);
    void syncLayoutMenu();
    void saveLayoutPrompt();
    void applyLayoutByName(const QString &name);
    void openLayoutManager();
    void onLayoutApplied();
    void registerToolsMenu();
    void registerSessionCommand();
    // 扩展命令注册与对话框（命令面板/回收站/文件对比），独立文件避免主窗口超行数。
    void registerExtraCommands();
    void addExtraToolActions();
    void openCommandPalette();
    void openTrashDialog(); void openDiffDialog();
    void editTextAction();
    void openMetadataFilter(); void openContextMenuDialog();
    void openColumnSettings();
    void syncToolsMenu();
    void rebuildSendToMenu();
    void sendSelectionTo(const QString &id);
    void openSendTargetsDialog();
    void openGlobalHotkeyDialog();
    void openFileTypeSettings();
    void openScriptDialog();
    void openSyncDialog();
    void openRemoteDialog();
    void openTaskQueueDialog();
    void openOperationHistoryDialog();
    void openRemoteInPane();
    void refreshPanesForFileTypes();
    void searchInCurrentFolder();
    void showRecursiveFind();
    void showDuplicateFind();
    void openFromSearch(const QString &absPath);
    void revealFromSearch(const QString &absPath);
    void openSelection();
    void openSelectionWith();
    void viewImagesAction();
    void convertImagesAction();
    void copySelectionAction();
    void cutSelectionAction();
    void pasteSelectionAction();
    void renameSelectionAction();
    void batchRenameAction();
    void extractArchiveAction(bool intoFolder);
    void trashSelectionAction();
    void deleteSelectionAction();
    void showPropertiesAction();
    void newFolderAction();
    void newFileAction();
    void newDocumentAction(int kind);
    void populateNewMenu(QMenu *menu);
    void compressSelectionAction(const QString &format);
    void compressDialogAction();
    void burnSelectionAction();
    void checksumAction();
    void selectByPatternAction();
    void undoAction();

    commands::WorkspaceController *m_workspace = nullptr;
    commands::CommandRegistry *m_commands = nullptr;
    commands::QuickSearchController *m_quickSearch = nullptr;
    commands::SearchPresetController *m_searchPresets = nullptr;
    commands::FindToolsController *m_findTools = nullptr;
    commands::AppearanceController *m_appearance = nullptr;
    commands::IntegrationController *m_integration = nullptr;
    commands::ShortcutController *m_shortcuts = nullptr;
    commands::ToolbarController *m_toolbarCustom = nullptr;
    commands::LayoutController *m_layouts = nullptr;
    commands::SendToController *m_sendTo = nullptr;
    commands::GlobalHotkeyController *m_globalHotkey = nullptr;
    commands::FileTypeController *m_fileTypes = nullptr;
    commands::ScriptController *m_script = nullptr;
    commands::SyncController *m_sync = nullptr;
    commands::RemoteController *m_remote = nullptr;
    commands::TrashController *m_trash = nullptr;
    commands::DiffController *m_diff = nullptr;
    QHash<QString, QAction *> m_commandActions;
    QList<QAction *> m_toolBarSeparators;
    QToolBar *m_toolBar = nullptr;
    QActionGroup *m_appearanceGroup = nullptr;
    QActionGroup *m_densityGroup = nullptr;
    QActionGroup *m_fontGroup = nullptr;
    QAction *m_fadeAction = nullptr;
    QMenu *m_layoutMenu = nullptr;
    QMenu *m_sendToMenu = nullptr;
    QMenu *m_toolsMenu = nullptr;
    QAction *m_defaultManagerAction = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWidget *m_browsePage = nullptr;
    QSplitter *m_paneSplitter = nullptr;
    PaneWidget *m_leftPane = nullptr;
    PaneWidget *m_rightPane = nullptr;
    SidebarWidget *m_sidebar = nullptr;
    TitleBar *m_titleBar = nullptr;
    FlatMenuBar *m_menuBar = nullptr;
    QSizeGrip *m_sizeGrip = nullptr;
    QuickSearchPanel *m_searchPage = nullptr;
    QLabel *m_statusLabel = nullptr;
    QAction *m_dualAction = nullptr;
    QAction *m_hiddenAction = nullptr;
    QAction *m_previewAction = nullptr;
    QAction *m_restoreSessionAction = nullptr;
    QShortcut *m_searchEscape = nullptr;
    QPointer<QDialog> m_taskQueueDialog;
    QPointer<QDialog> m_operationHistoryDialog;
    ToastWidget *m_toast = nullptr;
    QHash<quint64, QString> m_taskDescriptions;
};

} // namespace ui
} // namespace miaolan
