#pragma once

#include "domain/PreviewData.h"
#include "domain/SearchModels.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class QTimer;

namespace miaolan {
namespace services {
class PreviewService;
class SearchService;
class SettingsStore;
}

namespace commands {

class PreviewController;
class RemoteController;

// 快速检索命令层控制器：检索页与索引配置的唯一入口。
// 负责配置持久化（settings.json 的 search/roots、search/excludes、search/remoteSources）、
// 防串号查询转发、结果预览，以及索引维护（重扫/重建/校验根目录/同步远程索引源）。
class QuickSearchController : public QObject
{
    Q_OBJECT

public:
    QuickSearchController(services::SearchService *search, services::PreviewService *preview,
                          services::SettingsStore *settings, RemoteController *remote = nullptr,
                          QObject *parent = nullptr);

    static QStringList defaultRoots();
    static QStringList defaultExcludes();
    static constexpr int kResultLimit = 5000;

    void start();

    QStringList roots() const;
    QStringList excludes() const;
    QString currentQuery() const { return m_query; }
    domain::FilterSpec currentFilter() const { return m_filter; }
    const QVector<domain::SearchResult> &results() const { return m_results; }
    QString status() const { return m_status; }
    bool isIndexReady() const;
    bool isScanning() const;
    int indexedCount() const;
    QString dbPath() const;

    // 发起查询（面板防抖后调用）；只转发最新一次请求的结果。
    void search(const QString &query, const domain::FilterSpec &filter);
    void clearResults();

    // 预览选中结果。
    void previewPath(const QString &path);
    void previewMorePages(int firstPage, int lastPage);
    void clearPreview();

    // 配置与维护（保存后立即生效并重扫）。
    bool saveRoots(const QStringList &roots);
    bool saveExcludes(const QStringList &excludes);
    // 一次保存目录与排除规则，只触发一次重扫。
    bool saveConfig(const QStringList &roots, const QStringList &excludes);
    void rescan();
    void rebuildIndex();
    void cancelScan();
    // 返回当前不可用（不存在/非目录/不可读）的根目录列表。
    QStringList invalidRoots(const QStringList &roots) const;

    // 远程索引源（FTP / FTPS / SFTP）：配置持久化到 search/remoteSources，变化后自动协调同步。
    RemoteController *remoteController() const { return m_remote; }
    QVector<domain::RemoteIndexSource> remoteSources() const { return m_remoteSources; }
    // 校验并保存远程索引源：要求连接存在、目录不重复且互不包含；移除的源会清理索引。
    bool saveRemoteSources(const QVector<domain::RemoteIndexSource> &sources,
                           QString *error = nullptr);
    // 重新同步所有已配置的远程索引源（远程目录无变更监听，定时/手动/保存后触发）。
    void syncRemoteSources();
    // 远程索引源自动后台刷新间隔（分钟，0 表示关闭；默认 30，范围 0–1440）。
    int remoteAutoRefreshMinutes() const { return m_remoteRefreshMinutes; }
    bool setRemoteAutoRefreshMinutes(int minutes, QString *error = nullptr);
    bool isRemoteAutoRefreshActive() const;

    // 文本内容索引开关（search/contentEnabled）：开启后扫描/文件变更时自动补齐内容索引。
    bool contentSearchEnabled() const { return m_contentSearchEnabled; }
    bool setContentSearchEnabled(bool enabled, QString *error = nullptr);
    bool syncRemoteSource(const QString &connectionId, const QString &remotePath,
                          QString *error = nullptr);

signals:
    void resultsChanged(const QVector<miaolan::domain::SearchResult> &results, bool truncated,
                        qint64 elapsedMs);
    void searchStarted();
    void statusChanged(const QString &status);
    void indexChanged();
    void previewChanged(const miaolan::domain::PreviewData &data);
    void remoteSyncFinished(const QString &uri, bool ok, int indexed, const QString &error);

private slots:
    void onSearchFinished(quint64 requestId,
                          const QVector<miaolan::domain::SearchResult> &results, bool truncated,
                          qint64 elapsedMs);
    void onRemoteConnectionsChanged();
    void onRemoteAutoRefreshTimeout();

private:
    void readRemoteSources();
    bool persistRemoteSources(QString *error);
    void scheduleRemoteAutoRefresh();

    services::SearchService *m_search = nullptr;
    services::PreviewService *m_preview = nullptr;
    services::SettingsStore *m_settings = nullptr;
    RemoteController *m_remote = nullptr;
    PreviewController *m_previewController = nullptr;
    QVector<domain::RemoteIndexSource> m_remoteSources;
    QTimer *m_remoteRefreshTimer = nullptr;
    int m_remoteRefreshMinutes = 30;
    bool m_contentSearchEnabled = false;
    QString m_query;
    domain::FilterSpec m_filter;
    QVector<domain::SearchResult> m_results;
    QString m_status;
    quint64 m_lastRequestId = 0;
};

} // namespace commands
} // namespace miaolan
