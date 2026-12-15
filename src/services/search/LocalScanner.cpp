#include "services/search/LocalScanner.h"

#include "services/search/IndexStore.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSet>

namespace miaolan {
namespace services {
namespace {

constexpr int kProgressBatch = 500;

QString relativeToRoot(const QString &absPath, const QString &root)
{
    if (root.isEmpty() || absPath == root) {
        return QString();
    }
    const QString prefix = root.endsWith(QLatin1Char('/')) ? root : root + QLatin1Char('/');
    if (absPath.startsWith(prefix)) {
        return absPath.mid(prefix.size());
    }
    return absPath;
}

} // namespace

ExcludeMatcher::ExcludeMatcher(const QStringList &patterns)
{
    for (const QString &raw : patterns) {
        const QString pattern = raw.trimmed();
        if (pattern.isEmpty()) {
            continue;
        }
        Rule rule;
        rule.pattern = pattern;
        rule.hasWildcard = pattern.contains(QLatin1Char('*')) || pattern.contains(QLatin1Char('?'));
        if (rule.hasWildcard) {
            rule.regex = QRegularExpression(
                QRegularExpression::wildcardToRegularExpression(pattern),
                QRegularExpression::CaseInsensitiveOption);
        }
        m_rules.append(rule);
    }
}

bool ExcludeMatcher::excluded(const QString &absPath, const QString &root) const
{
    const QString rel = relativeToRoot(absPath, root);
    if (rel.isEmpty()) {
        return false;
    }
    const QStringList parts = rel.split(QLatin1Char('/'), QString::SkipEmptyParts);
    for (const QString &part : parts) {
        // 隐藏项（隐藏文件/目录）默认不入索引。
        if (part.startsWith(QLatin1Char('.'))) {
            return true;
        }
        for (const Rule &rule : m_rules) {
            if (part.compare(rule.pattern, Qt::CaseInsensitive) == 0
                || part.contains(rule.pattern, Qt::CaseInsensitive)
                || (rule.hasWildcard && rule.regex.match(part).hasMatch())) {
                return true;
            }
        }
    }
    for (const Rule &rule : m_rules) {
        if (rule.hasWildcard && rule.regex.match(rel).hasMatch()) {
            return true;
        }
    }
    return false;
}

QStringList LocalScanner::defaultExcludes()
{
    return {
        QStringLiteral(".git"),
        QStringLiteral("node_modules"),
        QStringLiteral(".cache"),
        QStringLiteral("build"),
        QStringLiteral("__pycache__")
    };
}

domain::EntryRecord LocalScanner::makeEntry(const QFileInfo &info, qint64 sourceId,
                                            const QString &root)
{
    domain::EntryRecord entry;
    entry.sourceId = sourceId;
    entry.sourceType = domain::SourceType::Local;
    entry.parentId = 0;
    entry.name = info.fileName();
    entry.absPath = info.absoluteFilePath();
    entry.relPath = relativeToRoot(entry.absPath, root);
    entry.size = info.isDir() ? 0 : info.size();
    entry.mtime = info.lastModified().toSecsSinceEpoch();
    entry.isDir = info.isDir();
    return entry;
}

ScanReport LocalScanner::scan(IndexStore *store, const QStringList &roots,
                              const QStringList &excludes, const std::atomic_bool *cancel,
                              const ProgressFn &progress) const
{
    ScanReport report;
    if (!store || !store->isOpen()) {
        report.error = QStringLiteral("索引库未初始化");
        return report;
    }
    if (roots.isEmpty()) {
        report.error = QStringLiteral("尚未配置搜索目录");
        return report;
    }

    const ExcludeMatcher matcher(excludes);
    const auto cancelled = [cancel]() { return cancel != nullptr && cancel->load(); };

    QStringList canonicalRoots;
    for (const QString &raw : roots) {
        const QString root = QDir(raw).canonicalPath();
        if (root.isEmpty() || !QFileInfo(root).isDir()) {
            if (report.error.isEmpty()) {
                report.error = QStringLiteral("目录不存在或不可读: %1").arg(raw);
            }
            continue;
        }
        if (!canonicalRoots.contains(root)) {
            canonicalRoots.append(root);
        }
    }

    // 已从配置中移除的根：清掉其数据源与条目。
    QVector<domain::SourceRecord> existingSources;
    store->loadSources(&existingSources);
    for (const domain::SourceRecord &source : existingSources) {
        if (source.type == domain::SourceType::Local && !canonicalRoots.contains(source.root)) {
            store->deleteSource(source.id);
        }
    }

    for (const QString &root : canonicalRoots) {
        if (cancelled()) {
            report.cancelled = true;
            break;
        }
        domain::SourceRecord source;
        source.type = domain::SourceType::Local;
        source.uri = QStringLiteral("file://%1").arg(root);
        source.root = root;
        source.status = QStringLiteral("扫描中");
        const qint64 sourceId = store->ensureSource(source);
        if (sourceId <= 0) {
            if (report.error.isEmpty()) {
                report.error = QStringLiteral("无法创建数据源: %1").arg(root);
            }
            continue;
        }

        QVector<domain::EntryRecord> existingEntries;
        store->loadEntriesBySource(sourceId, &existingEntries);
        QSet<QString> stale;
        for (const domain::EntryRecord &entry : existingEntries) {
            stale.insert(entry.absPath);
        }

        if (!store->beginTransaction()) {
            if (report.error.isEmpty()) {
                report.error = QStringLiteral("无法开始索引事务");
            }
            continue;
        }
        bool inTransaction = true;
        int batch = 0;
        QStringList stack;
        stack.append(root);

        while (!stack.isEmpty() && !report.cancelled) {
            const QString dir = stack.takeLast();
            QDir directory(dir);
            if (!directory.exists()) {
                continue;
            }
            const QFileInfoList infos = directory.entryInfoList(
                QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
                QDir::Name);
            for (const QFileInfo &info : infos) {
                if (cancelled()) {
                    report.cancelled = true;
                    break;
                }
                const QString absPath = info.absoluteFilePath();
                if (matcher.excluded(absPath, root)) {
                    continue;
                }
                const domain::EntryRecord entry = makeEntry(info, sourceId, root);
                stale.remove(absPath);

                bool changed = false;
                if (!store->upsertEntryIfChanged(entry, &changed) && report.error.isEmpty()) {
                    report.error = QStringLiteral("写入索引失败: %1").arg(absPath);
                }
                if (changed) {
                    ++report.changed;
                }
                ++report.scanned;
                ++batch;
                // 符号链接目录只入索引、不跟进，避免目录环。
                if (info.isDir() && !info.isSymLink()) {
                    stack.append(absPath);
                }
                if (batch >= kProgressBatch) {
                    if (inTransaction) {
                        store->commitTransaction();
                        inTransaction = store->beginTransaction();
                    }
                    batch = 0;
                    if (progress) {
                        progress(report.scanned, dir);
                    }
                }
            }
        }

        if (!report.cancelled && !stale.isEmpty()) {
            for (const QString &gone : stale) {
                if (cancelled()) {
                    report.cancelled = true;
                    break;
                }
                store->deleteEntryTree(sourceId, gone);
            }
        }
        if (inTransaction) {
            store->commitTransaction();
        }
        if (progress) {
            progress(report.scanned, root);
        }
    }

    if (progress) {
        progress(report.scanned, QString());
    }
    return report;
}

bool LocalScanner::refreshDirectory(IndexStore *store, qint64 sourceId, const QString &root,
                                    const QString &dirPath, const QStringList &excludes,
                                    const std::atomic_bool *cancel) const
{
    if (!store || !store->isOpen() || sourceId <= 0 || dirPath.isEmpty()) {
        return false;
    }
    const ExcludeMatcher matcher(excludes);
    if (dirPath != root && matcher.excluded(dirPath, root)) {
        return store->deleteEntryTree(sourceId, dirPath);
    }

    QVector<domain::EntryRecord> children;
    store->loadChildEntries(sourceId, dirPath, &children);
    QSet<QString> existing;
    for (const domain::EntryRecord &child : children) {
        existing.insert(child.absPath);
    }

    QStringList newDirectories;
    const QFileInfo dirInfo(dirPath);
    if (dirInfo.exists() && dirInfo.isDir()) {
        QDir directory(dirPath);
        const QFileInfoList infos = directory.entryInfoList(
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::Name);
        for (const QFileInfo &info : infos) {
            if (cancel != nullptr && cancel->load()) {
                return false;
            }
            const QString absPath = info.absoluteFilePath();
            if (matcher.excluded(absPath, root)) {
                continue;
            }
            const bool wasKnown = existing.remove(absPath);
            if (!wasKnown && info.isDir() && !info.isSymLink()) {
                newDirectories.append(absPath);
            }
            store->upsertEntryIfChanged(makeEntry(info, sourceId, root), nullptr);
        }
    }

    for (const QString &gone : existing) {
        if (cancel != nullptr && cancel->load()) {
            return false;
        }
        store->deleteEntryTree(sourceId, gone);
    }
    // 新移入/复制进来的目录：补全其子树，避免只索引到目录本身。
    for (const QString &subdir : newDirectories) {
        if (!refreshDirectory(store, sourceId, root, subdir, excludes, cancel)) {
            return false;
        }
    }
    return true;
}

} // namespace services
} // namespace miaolan
