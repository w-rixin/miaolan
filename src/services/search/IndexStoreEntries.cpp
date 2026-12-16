#include "services/search/IndexStore.h"

#include <QMutexLocker>
#include <QStringList>

#include <sqlite3.h>

namespace miaolan {
namespace services {
namespace {

const char *const kEntryColumns =
    "id,source_id,source_type,parent_id,name,rel_path,abs_path,size,mtime,is_dir";

void bindText(sqlite3_stmt *stmt, int index, const QString &value)
{
    const QByteArray bytes = value.toUtf8();
    sqlite3_bind_text(stmt, index, bytes.constData(), bytes.size(), SQLITE_TRANSIENT);
}

QString columnText(sqlite3_stmt *stmt, int column)
{
    const unsigned char *raw = sqlite3_column_text(stmt, column);
    if (!raw) {
        return QString();
    }
    return QString::fromUtf8(reinterpret_cast<const char *>(raw));
}

domain::EntryRecord readEntryRow(sqlite3_stmt *stmt)
{
    domain::EntryRecord entry;
    entry.id = sqlite3_column_int64(stmt, 0);
    entry.sourceId = sqlite3_column_int64(stmt, 1);
    entry.sourceType = sqlite3_column_int(stmt, 2) == static_cast<int>(domain::SourceType::Ftp)
                           ? domain::SourceType::Ftp
                           : domain::SourceType::Local;
    entry.parentId = sqlite3_column_int64(stmt, 3);
    entry.name = columnText(stmt, 4);
    entry.relPath = columnText(stmt, 5);
    entry.absPath = columnText(stmt, 6);
    entry.size = sqlite3_column_int64(stmt, 7);
    entry.mtime = sqlite3_column_int64(stmt, 8);
    entry.isDir = sqlite3_column_int(stmt, 9) != 0;
    return entry;
}

void bindEntryRow(sqlite3_stmt *stmt, const domain::EntryRecord &entry, bool updateExisting,
                  qint64 existingId)
{
    sqlite3_bind_int64(stmt, 1, entry.sourceId);
    sqlite3_bind_int(stmt, 2, static_cast<int>(entry.sourceType));
    sqlite3_bind_int64(stmt, 3, entry.parentId);
    bindText(stmt, 4, entry.name);
    bindText(stmt, 5, entry.relPath);
    if (updateExisting) {
        sqlite3_bind_int64(stmt, 6, entry.size);
        sqlite3_bind_int64(stmt, 7, entry.mtime);
        sqlite3_bind_int(stmt, 8, entry.isDir ? 1 : 0);
        sqlite3_bind_int64(stmt, 9, existingId);
    } else {
        bindText(stmt, 6, entry.absPath);
        sqlite3_bind_int64(stmt, 7, entry.size);
        sqlite3_bind_int64(stmt, 8, entry.mtime);
        sqlite3_bind_int(stmt, 9, entry.isDir ? 1 : 0);
    }
}

} // namespace

qint64 IndexStore::findEntryIdByPathLocked(const QString &absPath) const
{
    if (!m_db) {
        return 0;
    }
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql = "SELECT id FROM entries WHERE abs_path=?1;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return 0;
    }
    bindText(stmt, 1, absPath);
    qint64 id = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        id = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return id;
}

void IndexStore::appendChangeLocked(domain::ChangeOp op, qint64 sourceId, const QString &absPath)
{
    if (!m_db) {
        return;
    }
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql = "INSERT INTO changes(op,source_id,abs_path) VALUES(?1,?2,?3);";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return;
    }
    sqlite3_bind_int(stmt, 1, static_cast<int>(op));
    sqlite3_bind_int64(stmt, 2, sourceId);
    bindText(stmt, 3, absPath);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

bool IndexStore::writeEntryLocked(const domain::EntryRecord &entry, bool updateExisting,
                                  qint64 existingId)
{
    sqlite3_stmt *stmt = nullptr;
    const char *sql = updateExisting
                          ? "UPDATE entries SET source_id=?1,source_type=?2,parent_id=?3,name=?4,"
                            "rel_path=?5,size=?6,mtime=?7,is_dir=?8 WHERE id=?9;"
                          : "INSERT INTO entries(source_id,source_type,parent_id,name,rel_path,"
                            "abs_path,size,mtime,is_dir) VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9);";
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bindEntryRow(stmt, entry, updateExisting, existingId);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

bool IndexStore::upsertEntry(const domain::EntryRecord &entry)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || entry.absPath.isEmpty()) {
        return false;
    }
    const qint64 existingId = findEntryIdByPathLocked(entry.absPath);
    const bool ok = writeEntryLocked(entry, existingId > 0, existingId);
    if (ok) {
        appendChangeLocked(domain::ChangeOp::Upsert, entry.sourceId, entry.absPath);
    }
    return ok;
}

bool IndexStore::upsertEntryIfChanged(const domain::EntryRecord &entry, bool *changed)
{
    if (changed) {
        *changed = false;
    }
    QMutexLocker locker(&m_mutex);
    if (!m_db || entry.absPath.isEmpty()) {
        return false;
    }

    qint64 existingId = 0;
    bool same = false;
    sqlite3_stmt *stmt = nullptr;
    const QByteArray selectSql =
        "SELECT id,size,mtime,is_dir FROM entries WHERE abs_path=?1;";
    if (sqlite3_prepare_v2(m_db, selectSql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bindText(stmt, 1, entry.absPath);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        existingId = sqlite3_column_int64(stmt, 0);
        same = sqlite3_column_int64(stmt, 1) == entry.size
               && sqlite3_column_int64(stmt, 2) == entry.mtime
               && (sqlite3_column_int(stmt, 3) != 0) == entry.isDir;
    }
    sqlite3_finalize(stmt);
    if (existingId > 0 && same) {
        return true;
    }

    const bool ok = writeEntryLocked(entry, existingId > 0, existingId);
    if (ok) {
        appendChangeLocked(domain::ChangeOp::Upsert, entry.sourceId, entry.absPath);
        if (changed) {
            *changed = true;
        }
    }
    return ok;
}

bool IndexStore::deleteEntryByPath(qint64 sourceId, const QString &absPath)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || absPath.isEmpty()) {
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql = "DELETE FROM entries WHERE source_id=?1 AND abs_path=?2;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, sourceId);
    bindText(stmt, 2, absPath);
    // 内容行通过 entries 子查询定位，须先于条目删除清理，否则子查询已为空。
    deleteContentForPathsLocked(sourceId, absPath, false);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    const int changed = sqlite3_changes(m_db);
    sqlite3_finalize(stmt);
    if (ok && changed > 0) {
        appendChangeLocked(domain::ChangeOp::RemovePath, sourceId, absPath);
    }
    return ok;
}

bool IndexStore::deleteEntryTree(qint64 sourceId, const QString &absPath)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || absPath.isEmpty()) {
        return false;
    }
    const QString prefix = absPath + QLatin1Char('/');
    const QString upper = absPath + QLatin1Char('0');
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql =
        "DELETE FROM entries WHERE source_id=?1 "
        "AND (abs_path=?2 OR (abs_path>=?3 AND abs_path<?4));";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, sourceId);
    bindText(stmt, 2, absPath);
    bindText(stmt, 3, prefix);
    bindText(stmt, 4, upper);
    // 同上：先按路径树清理内容行，再删除条目。
    deleteContentForPathsLocked(sourceId, absPath, true);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    const int changed = sqlite3_changes(m_db);
    sqlite3_finalize(stmt);
    if (ok && changed > 0) {
        appendChangeLocked(domain::ChangeOp::RemovePath, sourceId, absPath);
    }
    return ok;
}

bool IndexStore::deleteEntriesBySource(qint64 sourceId)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db) {
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql = "DELETE FROM entries WHERE source_id=?1;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, sourceId);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    if (ok) {
        sqlite3_stmt *contentStmt = nullptr;
        if (sqlite3_prepare_v2(m_db, "DELETE FROM content WHERE source_id=?1;", -1,
                               &contentStmt, nullptr)
            == SQLITE_OK) {
            sqlite3_bind_int64(contentStmt, 1, sourceId);
            sqlite3_step(contentStmt);
            sqlite3_finalize(contentStmt);
        }
        appendChangeLocked(domain::ChangeOp::RemoveSource, sourceId, QString());
    }
    return ok;
}

bool IndexStore::loadEntries(QVector<domain::EntryRecord> *out, QString *error) const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || !out) {
        return false;
    }
    out->clear();

    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql = QByteArray("SELECT ") + kEntryColumns + " FROM entries ORDER BY id;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        if (error) {
            *error = QString::fromUtf8(sqlite3_errmsg(m_db));
        }
        return false;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        out->append(readEntryRow(stmt));
    }
    sqlite3_finalize(stmt);
    return true;
}

bool IndexStore::loadEntriesBySource(qint64 sourceId, QVector<domain::EntryRecord> *out) const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || !out) {
        return false;
    }
    out->clear();

    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql =
        QByteArray("SELECT ") + kEntryColumns + " FROM entries WHERE source_id=?1 ORDER BY id;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, sourceId);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        out->append(readEntryRow(stmt));
    }
    sqlite3_finalize(stmt);
    return true;
}

bool IndexStore::loadChildEntries(qint64 sourceId, const QString &dirPath,
                                  QVector<domain::EntryRecord> *out) const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || !out || dirPath.isEmpty()) {
        return false;
    }
    out->clear();

    QString prefix = dirPath.endsWith(QLatin1Char('/')) ? dirPath : dirPath + QLatin1Char('/');
    if (dirPath == QStringLiteral("/")) {
        prefix = QStringLiteral("/");
    }
    const QString upper = prefix.left(prefix.size() - 1) + QLatin1Char('0');

    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql =
        QByteArray("SELECT ") + kEntryColumns
        + " FROM entries WHERE source_id=?1 AND abs_path>=?2 AND abs_path<?3 ORDER BY abs_path;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, sourceId);
    bindText(stmt, 2, prefix);
    bindText(stmt, 3, upper);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        domain::EntryRecord entry = readEntryRow(stmt);
        const QString rest = entry.absPath.mid(prefix.size());
        if (rest.isEmpty() || rest.contains(QLatin1Char('/'))) {
            continue;
        }
        out->append(entry);
    }
    sqlite3_finalize(stmt);
    return true;
}

bool IndexStore::loadEntryByPath(const QString &absPath, domain::EntryRecord *out) const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || !out || absPath.isEmpty()) {
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql =
        QByteArray("SELECT ") + kEntryColumns + " FROM entries WHERE abs_path=?1;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bindText(stmt, 1, absPath);
    bool found = false;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        *out = readEntryRow(stmt);
        found = true;
    }
    sqlite3_finalize(stmt);
    return found;
}

bool IndexStore::loadChangesSince(qint64 seq, QVector<domain::ChangeRecord> *out) const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || !out) {
        return false;
    }
    out->clear();

    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql =
        "SELECT seq,op,source_id,abs_path FROM changes WHERE seq>?1 ORDER BY seq;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, seq);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        domain::ChangeRecord change;
        change.seq = sqlite3_column_int64(stmt, 0);
        change.op = static_cast<domain::ChangeOp>(sqlite3_column_int(stmt, 1));
        change.sourceId = sqlite3_column_int64(stmt, 2);
        change.absPath = columnText(stmt, 3);
        out->append(change);
    }
    sqlite3_finalize(stmt);
    return true;
}

} // namespace services
} // namespace miaolan
