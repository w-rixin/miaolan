#pragma once

#include "domain/FileEntry.h"
#include "domain/PaneState.h"
#include "domain/ViewOrder.h"

#include <QList>
#include <QObject>
#include <QStringList>
#include <memory>
#include <atomic>

namespace miaolan {
namespace platform {
class InotifyWatcher;
}
namespace services {
class DirectoryLoader;
}

namespace commands {

// 单侧面板控制器：标签页、导航历史、异步目录加载、后台排序/过滤、inotify 自动刷新。
// 持有面板状态（PaneState），向 UI 发出状态变化信号；UI 只读查询数据。
class PaneController : public QObject
{
    Q_OBJECT

public:
    PaneController(services::DirectoryLoader *loader, const domain::PaneState &initial,
                   QObject *parent = nullptr);
    ~PaneController() override;

    const domain::PaneState &state() const { return m_state; }
    const domain::TabState &currentTab() const { return m_state.tabs.at(m_state.activeTab); }
    const QList<domain::FileEntry> &entries() const { return m_entries; }
    const domain::ViewOrder &viewOrder() const { return m_order; }
    bool isLoading() const { return m_loading; }
    QString loadError() const { return m_error; }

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

    // 导航
    void openPath(const QString &rawPath, bool recordHistory = true);
    void openInNewTab(const QString &rawPath, bool activate = true);
    void activateTab(int index);
    void closeTab(int index);
    void cycleTab(int delta);
    bool goBack();
    bool goForward();
    bool goUp();
    void refresh();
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

signals:
    void tabListChanged();
    void currentTabChanged();
    void viewChanged();
    void viewStateChanged();
    void historyChanged();
    void selectionChanged();

private slots:
    void onLoadFinished(quint64 requestId, const QString &path,
                        const QList<miaolan::domain::FileEntry> &entries, const QString &error);

private:
    static QString parentDirectory(const QString &absPath);
    void setupWatcher();
    void reload(bool keepContent);
    void scheduleOrder();
    QStringList visibleNames() const;
    domain::TabState &activeTabState();

    services::DirectoryLoader *m_loader = nullptr;
    platform::InotifyWatcher *m_watcher = nullptr;
    domain::PaneState m_state;
    QList<domain::FileEntry> m_entries;
    domain::ViewOrder m_order;
    bool m_loading = false;
    QString m_error;
    quint64 m_loadSeq = 0;
    quint64 m_orderSeq = 0;
    QStringList m_selectedNames;
    QString m_pendingSelection; // 等待目录加载完成后选中的绝对路径
    std::shared_ptr<std::atomic_bool> m_alive;
};

} // namespace commands
} // namespace miaolan
