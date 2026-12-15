#include "services/search/RecursiveFinder.h"

#include "infra/Runnable.h"
#include "services/search/LocalScanner.h"
#include "services/search/SearchFilter.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMetaObject>
#include <QRegularExpression>
#include <QThreadPool>

#include <functional>

namespace miaolan {
namespace services {
namespace {

void postMain(QObject *context, const std::shared_ptr<std::atomic_bool> &alive,
              std::function<void()> fn)
{
    if (!alive || !alive->load()) {
        return;
    }
    QMetaObject::invokeMethod(
        context, [alive, fn]() { if (alive->load()) { fn(); } }, Qt::QueuedConnection);
}

// 预编译名称匹配器，避免逐个文件重建正则。
class NameMatcher
{
public:
    NameMatcher(const QString &pattern, bool regexMode, bool caseSensitive)
        : m_pattern(pattern), m_caseSensitive(caseSensitive)
    {
        if (pattern.isEmpty()) {
            return;
        }
        const auto options = caseSensitive ? QRegularExpression::NoPatternOption
                                           : QRegularExpression::CaseInsensitiveOption;
        if (regexMode) {
            m_useRegex = true;
            m_regex = QRegularExpression(pattern, options);
        } else if (pattern.contains(QLatin1Char('*')) || pattern.contains(QLatin1Char('?'))) {
            m_useRegex = true;
            m_regex = QRegularExpression(QRegularExpression::wildcardToRegularExpression(pattern),
                                         options);
        }
    }

    bool matches(const QString &name) const
    {
        if (m_pattern.isEmpty()) {
            return true;
        }
        if (m_useRegex) {
            return m_regex.match(name).hasMatch();
        }
        return name.contains(m_pattern,
                             m_caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive);
    }

private:
    QString m_pattern;
    bool m_caseSensitive = false;
    bool m_useRegex = false;
    QRegularExpression m_regex;
};

} // namespace

RecursiveFinder::RecursiveFinder(QObject *parent)
    : QObject(parent),
      m_alive(std::make_shared<std::atomic_bool>(true)),
      m_cancel(std::make_shared<std::atomic_bool>(false)),
      m_running(std::make_shared<std::atomic_bool>(false))
{
    qRegisterMetaType<domain::SearchResult>("miaolan::domain::SearchResult");
    qRegisterMetaType<QVector<domain::SearchResult>>("QVector<miaolan::domain::SearchResult>");
    m_pool = new QThreadPool(this);
    m_pool->setMaxThreadCount(1);
}

RecursiveFinder::~RecursiveFinder()
{
    m_alive->store(false);
    m_cancel->store(true);
    if (m_pool) {
        m_pool->clear();
        m_pool->waitForDone();
    }
}

bool RecursiveFinder::isRunning() const
{
    return m_running->load();
}

void RecursiveFinder::cancel()
{
    m_cancel->store(true);
}

quint64 RecursiveFinder::start(const domain::RecursiveQuery &query)
{
    const quint64 requestId = ++m_nextId;
    if (m_running->load()) {
        emit failed(requestId, QStringLiteral("已有查找任务在进行中"));
        return requestId;
    }
    if (query.directory.trimmed().isEmpty()) {
        emit failed(requestId, QStringLiteral("请先选择要查找的目录"));
        return requestId;
    }
    const QFileInfo dirInfo(query.directory);
    if (!dirInfo.exists() || !dirInfo.isDir()) {
        emit failed(requestId, QStringLiteral("目录不存在或不可读：%1").arg(query.directory));
        return requestId;
    }
    QString patternError;
    if (!validateNamePattern(query.namePattern, query.regexMode, &patternError)) {
        emit failed(requestId, patternError);
        return requestId;
    }

    m_cancel->store(false);
    m_running->store(true);
    RecursiveFinder *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    m_pool->start(new infra::FunctionRunnable(
        [self, alive, requestId, query]() { self->performQuery(requestId, query); }));
    return requestId;
}

void RecursiveFinder::performQuery(quint64 requestId, const domain::RecursiveQuery &query)
{
    RecursiveFinder *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    const std::shared_ptr<std::atomic_bool> cancel = m_cancel;
    QElapsedTimer timer;
    timer.start();

    const QString root = QDir(query.directory).canonicalPath();
    const QStringList excludes =
        query.excludes.isEmpty() ? LocalScanner::defaultExcludes() : query.excludes;
    const ExcludeMatcher matcher(excludes);
    const NameMatcher nameMatcher(query.namePattern, query.regexMode, query.caseSensitive);

    const int limit = query.maxResults > 0 ? query.maxResults : 20000;
    int scanned = 0;
    int matched = 0;
    bool cancelled = false;
    bool truncated = false;
    QVector<domain::SearchResult> batch;
    QStringList stack;
    stack.append(root);

    while (!stack.isEmpty() && !cancelled && !truncated) {
        if (cancel->load()) {
            cancelled = true;
            break;
        }
        const QString dir = stack.takeLast();
        QDir directory(dir);
        if (!directory.exists()) {
            continue;
        }
        const QFileInfoList infos = directory.entryInfoList(
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::Name);
        for (const QFileInfo &info : infos) {
            if (cancel->load()) {
                cancelled = true;
                break;
            }
            const QString absPath = info.absoluteFilePath();
            if (matcher.excluded(absPath, root)) {
                continue;
            }
            ++scanned;
            const bool isDir = info.isDir();
            // 符号链接目录只参与匹配、不跟进，避免目录环。
            if (isDir && !info.isSymLink()) {
                stack.append(absPath);
            }
            if (!nameMatcher.matches(info.fileName())) {
                continue;
            }
            const qint64 size = isDir ? 0 : info.size();
            const qint64 mtime = info.lastModified().toSecsSinceEpoch();
            const QString extLower = lowerExtensionOf(info.fileName());
            if (!matchesFilterValues(extLower, isDir, size, mtime, absPath, query.filter)) {
                continue;
            }

            domain::SearchResult result;
            result.name = info.fileName();
            result.absPath = absPath;
            result.size = size;
            result.mtime = mtime;
            result.isDir = isDir;
            result.sourceType = domain::SourceType::Local;
            batch.append(result);
            ++matched;

            if (batch.size() >= kBatchSize) {
                const QVector<domain::SearchResult> chunk = batch;
                batch.clear();
                postMain(self, alive, [self, requestId, chunk, scanned, matched]() {
                    emit self->batchReady(requestId, chunk, scanned, matched);
                });
            }
            if (matched >= limit) {
                truncated = true;
                break;
            }
        }
    }

    if (!batch.isEmpty()) {
        const QVector<domain::SearchResult> chunk = batch;
        postMain(self, alive, [self, requestId, chunk, scanned, matched]() {
            emit self->batchReady(requestId, chunk, scanned, matched);
        });
    }
    const qint64 elapsed = timer.elapsed();
    m_running->store(false);
    postMain(self, alive, [self, requestId, matched, cancelled, truncated, elapsed]() {
        emit self->finished(requestId, matched, cancelled, truncated, elapsed);
    });
}

} // namespace services
} // namespace miaolan
