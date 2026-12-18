#pragma once

#include "domain/FileEntry.h"
#include "domain/PreviewData.h"

#include <QPoint>
#include <QSet>
#include <QStringList>
#include <QWidget>

class QBoxLayout;
class QButtonGroup;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QMenu;
class QSplitter;
class QTimer;
class QToolButton;

namespace miaolan {
namespace commands {
class LanController;
class PaneController;
class WorkspaceController;
}

namespace ui {

class AddressBar;
class FileView;
class PaneTabBar;
class PreviewPanel;

// 单侧面板：标签栏 + 地址栏 + 快速过滤 + 文件视图（详细/大图标）+ 状态行。
class PaneWidget : public QWidget
{
    Q_OBJECT

public:
    PaneWidget(commands::WorkspaceController *workspace, int paneIndex,
               QWidget *parent = nullptr);

    void setActive(bool active);
    bool isActive() const { return m_active; }
    void setPreviewVisible(bool visible);
    void openMetadataDialog();
    // 应用视图密度：rowHeight 详情行高，iconSide 大图标边长（<=0 取档位默认）。
    void applyViewAppearance(int rowHeight, int iconSide);
    void setNavigateFade(bool enabled);
    FileView *fileView() const { return m_fileView; }
    // 注入局域网快传控制器并接好视图按钮/通知（由主窗口统一调用）。
    void setLanController(commands::LanController *controller);

    // 远程面板操作（主窗口命令与右键菜单共用）：打开/下载、上传、新建/重命名/删除、粘贴上传。
    void openRemoteSelection();
    void newRemoteFolder();
    void renameRemoteSelection();
    void deleteRemoteSelection();
    void pasteIntoRemote();
    // 列表内联重命名（仅本地单选的普通目录/文件）：开始编辑返回 true。
    bool beginInlineRename();
    // 聚焦当前面板的快速过滤框（Ctrl+F）。
    void focusFilter();

private slots:
    void refreshTabs();
    void refreshCurrentTab();
    void refreshAddress();
    void refreshView();
    void refreshViewState();
    void refreshStatus();
    void refreshHistoryState();
    void onFilterTimeout();
    void onEntryActivated(int entryIndex);
    void onTreePathActivated(const QString &path);
    void onViewSelectionChanged();
    void onContextMenuRequested(const QPoint &globalPos, int entryIndex);
    void onFilesDropped(const QStringList &paths, const QString &targetDir, bool copy);
    void onRemoteTransferFinished(quint64 requestId, const QString &connectionId,
                                  const QString &message, bool ok, const QString &error);
    void onRemoteTransferProgress(quint64 requestId, const QString &connectionId,
                                  const QString &label, qint64 done, qint64 total);
    void onPreviewTimerTimeout();
    void onPreviewUpdated(quint64 sequence, const miaolan::domain::PreviewData &preview);

private:
    commands::PaneController *controller() const;
    void buildUi();
    void connectSignals();
    void connectMillerSignals();
    void connectExtraSignals(commands::PaneController *ctrl);
    void setupLanButton(QBoxLayout *statusRow, QButtonGroup *modeGroup);
    void appendLanSendToMenu(QMenu *menu, const QStringList &paths);
    void showTabContextMenu(const QPoint &pos);
    void syncSelectionFromController();
    void schedulePreviewUpdate();

    commands::WorkspaceController *m_workspace = nullptr;
    int m_paneIndex = 0;
    bool m_active = false;

    PaneTabBar *m_tabBar = nullptr;
    QFrame *m_tabSeparator = nullptr;
    QToolButton *m_newTabButton = nullptr;
    AddressBar *m_addressBar = nullptr;
    QSplitter *m_splitter = nullptr;
    QLineEdit *m_filterEdit = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QTimer *m_filterTimer = nullptr;
    FileView *m_fileView = nullptr;
    QLabel *m_statusLabel = nullptr;
    QComboBox *m_groupCombo = nullptr;
    QToolButton *m_detailsButton = nullptr;
    QToolButton *m_iconsButton = nullptr;
    QToolButton *m_columnsButton = nullptr;
    QToolButton *m_transferButton = nullptr;
    commands::LanController *m_lanController = nullptr;
    PreviewPanel *m_previewPanel = nullptr;
    QTimer *m_previewTimer = nullptr;
    bool m_syncingSelection = false;
    bool m_previewVisible = false;
    QSet<quint64> m_pendingRemote;

    void showRemoteContextMenu(const QPoint &globalPos, int entryIndex);
    void showArchiveContextMenu(const QPoint &globalPos, int entryIndex);
    void appendUploadToRemoteAction(QMenu *menu);
    void uploadSelectedToRemotePane();
    void uploadFilesToCurrentRemote();
    void uploadFolderToCurrentRemote();
    void copySelectionToOtherRemotePane();
    void downloadRemoteNames(const QStringList &names, const QString &localDir);
    bool handleRemoteDrop(const QStringList &paths, const QString &targetDir);
    void activateRemoteEntry(const domain::FileEntry &entry);
};

} // namespace ui
} // namespace miaolan
