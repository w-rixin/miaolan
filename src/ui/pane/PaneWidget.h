#pragma once

#include "domain/PreviewData.h"

#include <QPoint>
#include <QStringList>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QSplitter;
class QTabBar;
class QTimer;
class QToolButton;

namespace miaolan {
namespace commands {
class PaneController;
class WorkspaceController;
}

namespace ui {

class AddressBar;
class FileView;
class FolderTreeWidget;
class PreviewPanel;

// 单侧面板：标签栏 + 地址栏 + 可选目录树 + 快速过滤 + 文件视图（详细/大图标）+ 状态行。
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
    void onPreviewTimerTimeout();
    void onPreviewUpdated(quint64 sequence, const miaolan::domain::PreviewData &preview);

private:
    commands::PaneController *controller() const;
    void buildUi();
    void connectSignals();
    void syncSelectionFromController();
    void schedulePreviewUpdate();

    commands::WorkspaceController *m_workspace = nullptr;
    int m_paneIndex = 0;
    bool m_active = false;

    QTabBar *m_tabBar = nullptr;
    QToolButton *m_newTabButton = nullptr;
    AddressBar *m_addressBar = nullptr;
    QSplitter *m_splitter = nullptr;
    FolderTreeWidget *m_tree = nullptr;
    QLineEdit *m_filterEdit = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QTimer *m_filterTimer = nullptr;
    FileView *m_fileView = nullptr;
    QLabel *m_statusLabel = nullptr;
    QComboBox *m_groupCombo = nullptr;
    QToolButton *m_treeButton = nullptr;
    QToolButton *m_detailsButton = nullptr;
    QToolButton *m_iconsButton = nullptr;
    PreviewPanel *m_previewPanel = nullptr;
    QTimer *m_previewTimer = nullptr;
    bool m_syncingSelection = false;
    bool m_previewVisible = false;
};

} // namespace ui
} // namespace miaolan
