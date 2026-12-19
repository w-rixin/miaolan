#pragma once

#include "domain/FileEntry.h"
#include "domain/PaneState.h"
#include "domain/RemoteModels.h"
#include "domain/ViewOrder.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <memory>
#include <atomic>

namespace miaolan {
namespace platform {
class InotifyWatcher;
}
namespace services {
class DirectoryLoader;
class DirectorySizeCounter;
}

namespace commands {

class ExpansionController;
class MetadataController;
class RemoteController;

// 单侧面板控制器：标签页、导航历史、异步目录加载、后台排序/过滤、inotify 自动刷新。
// 持有面板状态（PaneState），向 UI 发出状态变化信号；UI 只读查询数据。
class PaneController : public QObject
{
    Q_OBJECT

public:
    PaneController(services::DirectoryLoader *loader, const domain::PaneState &initial,
                   QObject *parent = nullptr);
    PaneController(services::DirectoryLoader *loader, RemoteController *remote,
                   const domain::PaneState &initial, QObject *parent = nullptr);
    ~PaneController() override;

    const domain::PaneState &state() const { return m_state; }
    const domain::TabState &currentTab() const { return m_state.tabs.at(m_state.activeTab); }
    // 文件夹内联展开控制器（每个面板独立）；仅本地目录有效。
    ExpansionController *expansion() const { return m_expansion; }
    // 元数据筛选：注入元数据控制器（由 Application 统一提供）。
    void setMetadataController(MetadataController *metadata);
    void setStarOnly(bool enabled);
    void setColorFilter(const QString &colorKey);
    void setTagFilter(const QString &tag);
    bool hasMetadataFilter() const;
    const QList<domain::FileEntry> &entries() const { return m_entries; }
    const domain::ViewOrder &viewOrder() const { return m_order; }
    bool isLoading() const { return m_loading; }
    QString loadError() const { return m_error; }

    // 远程目录标签：remote://<连接 ID><远程路径>。浏览、排序与筛选复用本地面板管线。
    bool isRemoteTab() const;
    QString remoteConnectionId() const;
    QString remoteCurrentPath() const;
    void openRemote(const QString &connectionId, const QString &remotePath = QString());
    void openRemoteInNewTab(const QString &connectionId, const QString &remotePath = QString());

    bool canGoBack() const;
    bool canGoForward() const;
    bool canGoUp() const;

    // 选择（按文件名保存，刷新/过滤后仍存在的选中项保持选中）
    const QStringList &selectedNames() const { return m_selectedNames; }
    QStringList selectedPaths() const;
    int selectedCount() const { return m_selectedNames.size(); }
    void setSelectedNames(const QStringList &names);
    void selectAll();
    void clearSelection();
    void invertSelection();
    void selectByPattern(const QString &pattern);
    // 扩选同类：以第一个选中项为准，选中所有同扩展名文件（选中项为文件夹时选中所有文件夹）。
    void selectSameType();

    // 导航
    void openPath(const QString &rawPath, bool recordHistory = true);
    void openInNewTab(const QString &rawPath, bool activate = true);
    // 后台统计当前目录子文件夹的大小（仅本地目录，最多 kMaxFolderSizes 个）；
    // 结果通过 folderSizeReady(name, bytes) 逐个回填，缓存按名称保存在本控制器。
    void requestFolderSizes();
    // 已统计到的文件夹大小（按条目名）；未统计到的文件夹不在其中。
    qint64 cachedFolderSize(const QString &name) const;
    static constexpr int kMaxFolderSizes = 200;

    void activateTab(int index);
    void closeTab(int index);
    void closeOtherTabs(int keepIndex);
    void closeTabsRightOf(int index);
    // 拖拽排序后同步标签顺序（from/to 为移动前后的索引）。
    void moveTab(int from, int to);
    // 当前本地目录所在分区的可用/总字节数；远程标签、压缩包内或未知时返回 -1。
    qint64 availableBytes() const;
    qint64 totalBytes() const;
    void cycleTab(int delta);
    bool goBack();
    bool goForward();
    bool goUp();
    void refresh();
    // 静默刷新（inotify/操作完成后）：内容未变化时不重建视图，避免状态栏闪烁与列表抖动。
    void refreshQuiet();
    // 在面板中定位到指定本地文件：打开其父目录并选中（快速检索「打开所在位置」）。
    bool revealPath(const QString &absPath);

    // 整体应用标签布局（命名布局切换/会话恢复）：空面板回退主目录，活动标签越界夹紧，
    // 清空选择后重载当前目录。
    void applyState(const domain::PaneState &state);

    // 当前标签的视图设置
    void setViewMode(domain::ViewMode mode);
    void setSortField(domain::SortField field);
    void setSortOrder(domain::SortOrder order);
    void setGroupBy(domain::GroupBy groupBy);
    void setShowHidden(bool show);
    void setQuickFilter(const QString &text);
    // 按类型分类筛选当前目录（空串清除）；与 setQuickFilter 叠加生效。
    void setTypeFilter(const QString &category);
    void setTreeVisible(bool visible);
    void setColumnWidth(int column, int width);
    void setColumnHidden(int column, bool hidden);
    void setColumnOrder(const QVector<int> &order);

signals:
    void tabListChanged();
    void currentTabChanged();
    void viewChanged();
    void viewStateChanged();
    void historyChanged();
    void selectionChanged();
    // 单个文件夹大小统计完成（本地目录）；按条目名回填到列表与状态行。
    void folderSizeReady(const QString &name, qint64 bytes);
    // 文件夹内联展开状态变化（展开集合或子目录缓存更新）。
    void expansionChanged();

private slots:
    void onLoadFinished(quint64 requestId, const QString &path,
                        const QList<miaolan::domain::FileEntry> &entries, const QString &error);
    void onRemoteListFinished(quint64 requestId, const QString &connectionId,
                              const QString &remotePath,
                              const QVector<miaolan::domain::RemoteEntry> &entries, bool ok,
                              const QString &error);
    void onFolderSizeReady(quint64 requestId, const QString &path, qint64 bytes);

private:
    static QString parentDirectory(const QString &absPath);
    void setupWatcher();
    void setupExpansion();
    void syncExpansionForReload(const domain::TabState &tab);
    void reload(bool keepContent, bool quiet = false);
    static bool sameEntryLists(const QList<domain::FileEntry> &left,
                               const QList<domain::FileEntry> &right);
    void startRemoteLoad(const QString &tabPath, bool keepContent);
    void finishLoad(const QString &path, const QList<domain::FileEntry> &entries,
                    const QString &error);
    void scheduleOrder();
    QStringList visibleNames() const;
    domain::TabState &activeTabState();

    services::DirectoryLoader *m_loader = nullptr;
    ExpansionController *m_expansion = nullptr;
    MetadataController *m_metadata = nullptr;
    services::DirectorySizeCounter *m_sizeCounter = nullptr;
    RemoteController *m_remote = nullptr;
    platform::InotifyWatcher *m_watcher = nullptr;
    QHash<QString, qint64> m_folderSizes;
    QHash<quint64, QString> m_folderSizeRequests;
    QString m_folderSizePath;
    domain::PaneState m_state;
    QList<domain::FileEntry> m_entries;
    domain::ViewOrder m_order;
    bool m_loading = false;
    bool m_quietLoad = false;
    QString m_error;
    quint64 m_loadSeq = 0;
    quint64 m_orderSeq = 0;
    QStringList m_selectedNames;
    QString m_pendingSelection; // 等待目录加载完成后选中的绝对路径
    QString m_remoteConnectionId;
    QString m_remotePath;
    quint64 m_remoteRequest = 0;
    std::shared_ptr<std::atomic_bool> m_alive;
};

} // namespace commands
} // namespace miaolan
