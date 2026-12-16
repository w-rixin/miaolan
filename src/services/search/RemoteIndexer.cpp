#include "services/search/RemoteIndexer.h"

#include "services/remote/RemoteClient.h"
#include "services/search/IndexStore.h"
#include "services/search/LocalScanner.h"

#include <QDateTime>
#include <QSet>

namespace miaolan {
namespace services {
namespace {

constexpr int kProgressBatch = 500;

QString relativeToRemoteRoot(const QString &path, const QString &root)
{
    if (root == QLatin1String("/")) {
        return path.startsWith(QLatin1Char('/')) ? path.mid(1) : path;
    }
    if (path == root) {
        return QString();
    }
    const QString prefix = root + QLatin1Char('/');
    return path.startsWith(prefix) ? path.mid(prefix.size()) : path;
}

} // namespace

QString RemoteIndexer::sourceUri(const QString &connectionId, const QString &remotePath)
{
    return domain::makeRemoteTabPath(connectionId, remotePath);
}

RemoteScanReport RemoteIndexer::scan(
    const domain::RemoteConnection &connection, const QString &password,
    const QString &remoteRoot, const QStringList &excludes, const std::atomic_bool *cancel,
    const RemoteListFn &lister,
    const std::function<void(int scanned, const QString &currentDir)> &progress)
{
    RemoteScanReport report;
    QString root;
    QString normalizeError;
    if (!domain::normalizeRemotePath(remoteRoot, &root, &normalizeError)) {
        report.error = normalizeError;
        return report;
    }
    const QString connectionId = connection.id.trimmed();
    if (connectionId.isEmpty() || connection.host.trimmed().isEmpty()
        || domain::makeRemoteTabPath(connectionId, root).isEmpty()) {
        report.error = QStringLiteral("远程连接配置无效");
        return report;
    }

    const ExcludeMatcher matcher(excludes);
    const auto cancelled = [cancel]() { return cancel != nullptr && cancel->load(); };
    QStringList stack;
    stack.append(root);
    int batch = 0;
    while (!stack.isEmpty()) {
        if (cancelled()) {
            report.cancelled = true;
            break;
        }
        const QString dir = stack.takeLast();
        QVector<domain::RemoteEntry> listing;
        QString listError;
        const bool ok = lister ? lister(connection, dir, password, &listing, &listError)
                               : RemoteClient::list(connection, dir, password, &listing,
                                                    &listError);
        if (!ok) {
            if (dir == root) {
                report.entries.clear();
                report.error = listError.isEmpty()
                                   ? QStringLiteral("无法读取远程目录：%1").arg(dir)
                                   : listError;
                return report;
            }
            ++report.failedDirs;
            continue;
        }
        for (const domain::RemoteEntry &item : listing) {
            if (cancelled()) {
                report.cancelled = true;
                break;
            }
            if (!domain::isSafeRemoteName(item.name)) {
                continue;
            }
            const QString itemPath = domain::joinRemotePath(dir, item.name);
            if (itemPath.isEmpty()) {
                continue;
            }
            const QString relPath = relativeToRemoteRoot(itemPath, root);
            if (relPath.isEmpty()
                || matcher.excluded(QStringLiteral("/") + relPath, QStringLiteral("/"))) {
                continue;
            }
            domain::EntryRecord entry;
            entry.sourceType = domain::SourceType::Ftp;
            entry.name = item.name;
            entry.relPath = relPath;
            entry.absPath = domain::makeRemoteTabPath(connectionId, itemPath);
            if (entry.absPath.isEmpty()) {
                continue;
            }
            entry.size = item.isDir ? 0 : item.size;
            entry.mtime = item.mtime;
            entry.isDir = item.isDir;
            report.entries.append(entry);
            ++report.scanned;
            if (report.entries.size() >= kMaxEntries) {
                report.entries.clear();
                report.error = QStringLiteral("远程目录条目超过 %1 项，请选择更小的目录作为索引源")
                                   .arg(kMaxEntries);
                return report;
            }
            if (item.isDir) {
                stack.append(itemPath);
            }
        }
        ++batch;
        if (progress && (batch >= kProgressBatch || stack.isEmpty())) {
            batch = 0;
            progress(report.scanned, dir);
        }
        if (report.cancelled) {
            break;
        }
    }
    if (cancelled()) {
        report.cancelled = true;
    }
    return report;
}

bool RemoteIndexer::apply(IndexStore *store, const domain::RemoteConnection &connection,
                          const QString &remoteRoot, const RemoteScanReport &report, int *changed,
                          QString *error)
{
    if (changed) {
        *changed = 0;
    }
    const auto fail = [error](const QString &message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (!store || !store->isOpen()) {
        return fail(QStringLiteral("索引库未初始化"));
    }
    if (!report.error.isEmpty()) {
        return fail(report.error);
    }
    QString root;
    if (!domain::normalizeRemotePath(remoteRoot, &root, error)) {
        return false;
    }
    const QString uri = sourceUri(connection.id, root);
    if (uri.isEmpty()) {
        return fail(QStringLiteral("远程连接标识无效"));
    }

    domain::SourceRecord source;
    source.type = domain::SourceType::Ftp;
    source.uri = uri;
    source.root = root;
    source.enabled = true;
    source.status = QStringLiteral("同步中");
    const qint64 sourceId = store->ensureSource(source);
    if (sourceId <= 0) {
        return fail(QStringLiteral("无法创建远程索引源：%1").arg(uri));
    }

    QVector<domain::EntryRecord> existing;
    store->loadEntriesBySource(sourceId, &existing);
    QSet<QString> stale;
    for (const domain::EntryRecord &entry : existing) {
        stale.insert(entry.absPath);
    }

    if (!store->beginTransaction()) {
        return fail(QStringLiteral("无法开始索引事务"));
    }
    int changedCount = 0;
    QString writeError;
    for (domain::EntryRecord entry : report.entries) {
        entry.sourceId = sourceId;
        entry.sourceType = domain::SourceType::Ftp;
        stale.remove(entry.absPath);
        bool itemChanged = false;
        if (!store->upsertEntryIfChanged(entry, &itemChanged)) {
            writeError = QStringLiteral("写入索引失败：%1").arg(entry.absPath);
            break;
        }
        if (itemChanged) {
            ++changedCount;
        }
    }
    if (writeError.isEmpty()) {
        for (const QString &gone : stale) {
            if (!store->deleteEntryByPath(sourceId, gone)) {
                writeError = QStringLiteral("删除过期索引失败：%1").arg(gone);
                break;
            }
        }
    }
    if (!writeError.isEmpty()) {
        store->rollbackTransaction();
        return fail(writeError);
    }
    store->commitTransaction();

    source.id = sourceId;
    source.lastSync = QDateTime::currentSecsSinceEpoch();
    if (report.failedDirs > 0) {
        source.status = QStringLiteral("已同步（%1 个目录读取失败）").arg(report.failedDirs);
    } else {
        source.status = QStringLiteral("已同步");
    }
    store->updateSource(source);
    if (changed) {
        *changed = changedCount;
    }
    if (error) {
        error->clear();
    }
    return true;
}

} // namespace services
} // namespace miaolan
