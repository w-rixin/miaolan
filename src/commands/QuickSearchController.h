#pragma once

#include "domain/PreviewData.h"
#include "domain/SearchModels.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace miaolan {
namespace services {
class PreviewService;
class SearchService;
class SettingsStore;
}

namespace commands {

class PreviewController;

// 快速检索命令层控制器：检索页与索引配置的唯一入口。
// 负责配置持久化（settings.json 的 search/roots、search/excludes）、防串号查询转发、
// 结果预览，以及索引维护（重扫/重建/校验根目录）。
class QuickSearchController : public QObject
{
    Q_OBJECT

public:
    QuickSearchController(services::SearchService *search, services::PreviewService *preview,
                          services::SettingsStore *settings, QObject *parent = nullptr);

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

signals:
    void resultsChanged(const QVector<miaolan::domain::SearchResult> &results, bool truncated,
                        qint64 elapsedMs);
    void searchStarted();
    void statusChanged(const QString &status);
    void indexChanged();
    void previewChanged(const miaolan::domain::PreviewData &data);

private slots:
    void onSearchFinished(quint64 requestId,
                          const QVector<miaolan::domain::SearchResult> &results, bool truncated,
                          qint64 elapsedMs);

private:
    services::SearchService *m_search = nullptr;
    services::PreviewService *m_preview = nullptr;
    services::SettingsStore *m_settings = nullptr;
    PreviewController *m_previewController = nullptr;
    QString m_query;
    domain::FilterSpec m_filter;
    QVector<domain::SearchResult> m_results;
    QString m_status;
    quint64 m_lastRequestId = 0;
};

} // namespace commands
} // namespace miaolan
