#include "commands/QuickSearchController.h"

#include "commands/PreviewController.h"
#include "commands/RemoteController.h"
#include "domain/RemoteModels.h"
#include "services/preview/PreviewService.h"
#include "services/search/SearchFilter.h"
#include "services/search/SearchService.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonValue>
#include <QTimer>

namespace miaolan {
namespace commands {
namespace {

const char *const kRootsKey = "search/roots";
const char *const kExcludesKey = "search/excludes";
const char *const kRemoteRefreshKey = "search/remoteAutoRefreshMinutes";
const char *const kContentEnabledKey = "search/contentEnabled";
constexpr int kDefaultRemoteRefreshMinutes = 30;
constexpr int kMaxRemoteRefreshMinutes = 1440;

QStringList stringListFromJson(const QJsonValue &value)
{
    QStringList result;
    const QJsonArray array = value.toArray();
    for (const QJsonValue &item : array) {
        const QString text = item.toString().trimmed();
        if (!text.isEmpty() && !result.contains(text)) {
            result.append(text);
        }
    }
    return result;
}

} // namespace

QuickSearchController::QuickSearchController(services::SearchService *search,
                                             services::PreviewService *preview,
                                             services::SettingsStore *settings,
                                             RemoteController *remote, QObject *parent)
    : QObject(parent), m_search(search), m_preview(preview), m_settings(settings),
      m_remote(remote)
{
    qRegisterMetaType<domain::SearchResult>("miaolan::domain::SearchResult");
    qRegisterMetaType<QVector<domain::SearchResult>>("QVector<miaolan::domain::SearchResult>");

    m_previewController = new PreviewController(m_preview, this);
    connect(m_previewController, &PreviewController::previewUpdated, this,
            [this](quint64, const domain::PreviewData &data) { emit previewChanged(data); });

    if (m_search) {
        connect(m_search, &services::SearchService::searchFinished, this,
                &QuickSearchController::onSearchFinished);
        connect(m_search, &services::SearchService::statusChanged, this,
                [this](const QString &status) {
                    m_status = status;
                    emit statusChanged(status);
                });
        connect(m_search, &services::SearchService::indexChanged, this,
                &QuickSearchController::indexChanged);
        connect(m_search, &services::SearchService::remoteSyncFinished, this,
                [this](const QString &uri, bool ok, int indexed, const QString &error) {
                    emit remoteSyncFinished(uri, ok, indexed, error);
                });
    }
    if (m_remote) {
        connect(m_remote, &RemoteController::connectionsChanged, this,
                &QuickSearchController::onRemoteConnectionsChanged);
    }
    m_remoteRefreshTimer = new QTimer(this);
    connect(m_remoteRefreshTimer, &QTimer::timeout, this,
            &QuickSearchController::onRemoteAutoRefreshTimeout);
    if (m_settings) {
        const QJsonValue refreshValue =
            m_settings->value(QString::fromLatin1(kRemoteRefreshKey));
        if (refreshValue.isDouble()) {
            const int minutes = refreshValue.toInt(kDefaultRemoteRefreshMinutes);
            if (minutes >= 0 && minutes <= kMaxRemoteRefreshMinutes) {
                m_remoteRefreshMinutes = minutes;
            }
        }
        m_contentSearchEnabled =
            m_settings->value(QString::fromLatin1(kContentEnabledKey)).toBool(false);
    }
}

QStringList QuickSearchController::defaultRoots()
{
    QStringList roots;
    const QString home = QDir::homePath();
    const QStringList candidates = {
        home,
        home + QStringLiteral("/Desktop"),
        home + QStringLiteral("/Documents"),
        home + QStringLiteral("/Downloads")
    };
    for (const QString &candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.exists() && info.isDir() && !roots.contains(candidate)) {
            roots.append(candidate);
        }
    }
    if (roots.isEmpty() && !home.isEmpty()) {
        roots.append(home);
    }
    return roots;
}

QStringList QuickSearchController::defaultExcludes()
{
    return services::SearchService::defaultExcludes();
}

void QuickSearchController::start()
{
    if (!m_search) {
        return;
    }
    QStringList roots;
    if (m_settings) {
        const QJsonValue rootsValue = m_settings->value(QString::fromLatin1(kRootsKey));
        if (rootsValue.isArray()) {
            roots = stringListFromJson(rootsValue);
        }
    }
    if (roots.isEmpty()) {
        roots = defaultRoots();
    }

    QStringList excludes = services::SearchService::defaultExcludes();
    if (m_settings) {
        const QJsonValue excludesValue = m_settings->value(QString::fromLatin1(kExcludesKey));
        if (excludesValue.isArray()) {
            excludes = stringListFromJson(excludesValue);
        }
    }
    readRemoteSources();
    m_search->setContentIndexing(m_contentSearchEnabled);
    const bool started = m_search->start(roots, excludes);
    if (started) {
        syncRemoteSources();
    }
    scheduleRemoteAutoRefresh();
}

void QuickSearchController::scheduleRemoteAutoRefresh()
{
    if (!m_remoteRefreshTimer) {
        return;
    }
    m_remoteRefreshTimer->stop();
    if (m_remoteRefreshMinutes > 0) {
        m_remoteRefreshTimer->start(m_remoteRefreshMinutes * 60 * 1000);
    }
}

void QuickSearchController::onRemoteAutoRefreshTimeout()
{
    if (!m_remote || m_remoteSources.isEmpty()) {
        return;
    }
    syncRemoteSources();
}

bool QuickSearchController::isRemoteAutoRefreshActive() const
{
    return m_remoteRefreshTimer && m_remoteRefreshTimer->isActive()
           && m_remoteRefreshMinutes > 0;
}

bool QuickSearchController::setRemoteAutoRefreshMinutes(int minutes, QString *error)
{
    if (error) {
        error->clear();
    }
    if (minutes < 0 || minutes > kMaxRemoteRefreshMinutes) {
        if (error) {
            *error = QStringLiteral("自动刷新间隔需在 0–%1 分钟之间").arg(kMaxRemoteRefreshMinutes);
        }
        return false;
    }
    const int previous = m_remoteRefreshMinutes;
    m_remoteRefreshMinutes = minutes;
    if (m_settings) {
        m_settings->setValue(QString::fromLatin1(kRemoteRefreshKey), minutes);
        QString saveError;
        if (!m_settings->save(&saveError)) {
            m_remoteRefreshMinutes = previous;
            m_settings->setValue(QString::fromLatin1(kRemoteRefreshKey), previous);
            if (error) {
                *error = saveError;
            }
            return false;
        }
    }
    scheduleRemoteAutoRefresh();
    return true;
}

QStringList QuickSearchController::roots() const
{
    return m_search ? m_search->roots() : QStringList();
}

QStringList QuickSearchController::excludes() const
{
    return m_search ? m_search->excludes() : QStringList();
}

bool QuickSearchController::isIndexReady() const
{
    return m_search && m_search->isReady();
}

bool QuickSearchController::isScanning() const
{
    return m_search && m_search->isScanning();
}

int QuickSearchController::indexedCount() const
{
    return m_search ? m_search->indexedCount() : 0;
}

QString QuickSearchController::dbPath() const
{
    return m_search ? m_search->dbPath() : QString();
}

void QuickSearchController::search(const QString &query, const domain::FilterSpec &filter)
{
    m_query = query;
    m_filter = filter;
    if (!m_search) {
        m_lastRequestId = 0;
        m_results.clear();
        emit resultsChanged(m_results, false, 0);
        return;
    }
    m_lastRequestId = m_search->requestSearch(query, filter, kResultLimit);
    emit searchStarted();
}

void QuickSearchController::clearResults()
{
    // 置 0 使所有在途请求的结果都被丢弃。
    m_lastRequestId = 0;
    if (!m_results.isEmpty()) {
        m_results.clear();
        emit resultsChanged(m_results, false, 0);
    }
}

void QuickSearchController::onSearchFinished(quint64 requestId,
                                             const QVector<domain::SearchResult> &results,
                                             bool truncated, qint64 elapsedMs)
{
    if (requestId != m_lastRequestId || requestId == 0) {
        return;
    }
    m_results = results;
    emit resultsChanged(results, truncated, elapsedMs);
}

void QuickSearchController::previewPath(const QString &path)
{
    // 远程文件不落地，预览服务无法读取；清空预览避免显示过期内容。
    if (domain::isRemoteTabPath(path)) {
        clearPreview();
        return;
    }
    if (m_previewController) {
        // 把当前检索词传给预览，文本预览据此高亮命中的关键字。
        const QStringList terms = services::splitSearchNeedles(services::normalizeQuery(m_query));
        m_previewController->requestPreview(path, terms);
    }
}

void QuickSearchController::previewMorePages(int firstPage, int lastPage)
{
    if (m_previewController) {
        m_previewController->requestPreviewRange(firstPage, lastPage);
    }
}

void QuickSearchController::clearPreview()
{
    if (m_previewController) {
        m_previewController->clear();
    }
}

bool QuickSearchController::saveRoots(const QStringList &roots)
{
    return saveConfig(roots, excludes());
}

bool QuickSearchController::saveExcludes(const QStringList &excludes)
{
    return saveConfig(roots(), excludes);
}

bool QuickSearchController::saveConfig(const QStringList &roots, const QStringList &excludes)
{
    QStringList cleanedRoots;
    for (const QString &raw : roots) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        const QString value = QDir(trimmed).absolutePath();
        if (!value.isEmpty() && !cleanedRoots.contains(value)) {
            cleanedRoots.append(value);
        }
    }
    if (cleanedRoots.isEmpty()) {
        return false;
    }
    QStringList cleanedExcludes;
    for (const QString &raw : excludes) {
        const QString value = raw.trimmed();
        if (!value.isEmpty() && !cleanedExcludes.contains(value)) {
            cleanedExcludes.append(value);
        }
    }

    if (m_settings) {
        m_settings->setValue(QString::fromLatin1(kRootsKey),
                             QJsonArray::fromStringList(cleanedRoots));
        m_settings->setValue(QString::fromLatin1(kExcludesKey),
                             QJsonArray::fromStringList(cleanedExcludes));
        QString error;
        if (!m_settings->save(&error)) {
            m_status = QStringLiteral("保存索引配置失败：%1").arg(error);
            emit statusChanged(m_status);
        }
    }
    if (m_search) {
        m_search->configure(cleanedRoots, cleanedExcludes);
    }
    return true;
}

void QuickSearchController::rescan()
{
    if (m_search) {
        m_search->rescan();
    }
}

void QuickSearchController::rebuildIndex()
{
    if (m_search) {
        m_search->rebuildIndex();
    }
}

void QuickSearchController::cancelScan()
{
    if (m_search) {
        m_search->cancelScan();
    }
}

QStringList QuickSearchController::invalidRoots(const QStringList &roots) const
{
    QStringList invalid;
    for (const QString &root : roots) {
        const QString trimmed = root.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        const QFileInfo info(trimmed);
        if (!info.exists() || !info.isDir() || !info.isReadable()) {
            invalid.append(trimmed);
        }
    }
    return invalid;
}

} // namespace commands
} // namespace miaolan
