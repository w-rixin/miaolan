#pragma once

#include "domain/ColumnEntry.h"
#include "domain/LayoutConfig.h"
#include "domain/Place.h"

#include <QList>
#include <QObject>
#include <QStringList>

namespace miaolan {
namespace services {
class DirectoryLoader;
class Favorites;
class OperationEngine;
class PreviewService;
}

namespace commands {

class CommandRegistry;
class ContextMenuController;
class FileActions;
class LanchatSendController;
class MetadataController;
class PaneController;
class PreviewController;
class RemoteController;
class TreeController;

// 工作区控制器：双面板、活动面板、收藏与侧栏位置、会话布局、内置命令注册。
class WorkspaceController : public QObject
{
    Q_OBJECT

public:
    WorkspaceController(services::DirectoryLoader *loader, services::Favorites *favorites,
                        services::OperationEngine *engine, services::PreviewService *preview,
                        const domain::LayoutConfig &restored, RemoteController *remote = nullptr,
                        QObject *parent = nullptr);
    ~WorkspaceController() override;

    PaneController *pane(int index) const;
    int activePane() const { return m_activePane; }
    void setActivePane(int index);

    bool dualPane() const { return m_dualPane; }
    void setDualPane(bool dual);
    // 交换左右两栏的标签/路径状态（含活动标签），便于对照浏览。
    void swapPanes();

    // 双栏联动浏览：一栏进入目录时，另一栏若有同名子目录则跟随。
    bool linkBrowse() const { return m_linkBrowse; }
    void setLinkBrowse(bool enabled);

    bool isFavorite(const QString &path) const;
    void toggleFavorite(const QString &path);
    QList<domain::Place> places() const;
    // 挂载网络共享地址（smb://、ftp://、dav://、nfs:// 等），返回可浏览的本地路径。
    QString mountNetworkLocation(const QString &url, QString *error = nullptr) const;
    // 列出指定目录的直接子目录名（排序、最多 limit 条），供侧栏收藏文件夹展开使用。
    QStringList subdirectories(const QString &path, int limit = 300) const;
    // 列出指定目录的直接子项（目录在前、按名排序；支持压缩包伪路径），供分栏视图逐级展开使用。
    // 每个子项的 path 为可直接导航的完整路径（本地绝对路径或 archive: 伪路径）。
    QList<domain::ColumnEntry> directoryEntries(const QString &path) const;
    // 最近访问过的本地目录（最新在前，最多 10 条），供地址栏下拉快速切换。
    QStringList recentPaths() const { return m_recentPaths; }
    void noteVisitedPath(const QString &path);

    domain::LayoutConfig layout() const;
    // 整体应用布局（命名布局切换）：面板标签、双栏/活动面板、分栏比例与预览可见性。
    void applyLayout(const domain::LayoutConfig &config);
    QList<int> splitterSizes() const { return m_splitterSizes; }
    void setSplitterSizes(const QList<int> &sizes);

    void openLocations(const QStringList &paths);
    void registerCommands(CommandRegistry *registry);
    // 扩展命令注册（左右栏互换等），独立文件避免主控制器超行数。
    void registerExtraCommands(CommandRegistry *registry);
    bool executeCommand(const QString &id) const;

    FileActions *fileActions() const { return m_fileActions; }
    LanchatSendController *lanchatSendController() const { return m_lanchatSend; }
    TreeController *treeController() const { return m_tree; }
    PreviewController *previewController(int index) const;
    MetadataController *metadataController() const { return m_metadata; }
    RemoteController *remoteController() const { return m_remote; }
    ContextMenuController *contextMenuController() const { return m_contextMenu; }
    CommandRegistry *registry() const { return m_registry; }
    void setMetadataController(MetadataController *metadata);
    void setContextMenuController(ContextMenuController *contextMenu)
    {
        m_contextMenu = contextMenu;
    }

    bool previewVisible() const { return m_previewVisible; }
    void setPreviewVisible(bool visible);

signals:
    void layoutChanged();
    void layoutApplied();
    void placesChanged();
    void activePaneChanged(int index);
    void dualPaneChanged(bool dual);
    void previewVisibleChanged(bool visible);
    void recentPathsChanged();

private:
    void saveFavorites();
    PaneController *activePaneController() const;
    void syncLinkedBrowse(PaneController *source);

    services::Favorites *m_favorites = nullptr;
    CommandRegistry *m_registry = nullptr;
    PaneController *m_panes[2] = {nullptr, nullptr};
    TreeController *m_tree = nullptr;
    FileActions *m_fileActions = nullptr;
    LanchatSendController *m_lanchatSend = nullptr;
    MetadataController *m_metadata = nullptr;
    ContextMenuController *m_contextMenu = nullptr;
    RemoteController *m_remote = nullptr;
    PreviewController *m_previewControllers[2] = {nullptr, nullptr};
    QList<int> m_splitterSizes;
    int m_activePane = 0;
    bool m_dualPane = true;
    bool m_previewVisible = false;
    bool m_linkBrowse = false;
    bool m_linking = false;
    QStringList m_recentPaths;
};

} // namespace commands
} // namespace miaolan
