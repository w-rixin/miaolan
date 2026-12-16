#include "services/search/IndexStore.h"

#include <QMutexLocker>
#include <QStringList>

#include <sqlite3.h>

namespace miaolan {
namespace services {
namespace {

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

QString escapeLikePattern(const QString &term)
{
    QString escaped;
    escaped.reserve(term.size() + 8);
    for (const QChar ch : term) {
        if (ch == QLatin1Char('\\') || ch == QLatin1Char('%') || ch == QLatin1Char('_')) {
            escaped.append(QLatin1Char('\\'));
        }
        escaped.append(ch);
    }
    return QLatin1Char('%') + escaped + QLatin1Char('%');
}

} // namespace

bool IndexStore::loadContentCandidates(qint64 maxSize, QVector<domain::ContentCandidate> *out,
                                       int limit) const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || !out) {
        return false;
    }
    out->clear();
    if (limit <= 0) {
        return true;
    }
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql =
        "SELECT e.id,e.source_id,e.mtime,e.abs_path FROM entries e "
        "LEFT JOIN content c ON c.entry_id=e.id "
        "WHERE e.is_dir=0 AND e.size<=?1 AND e.abs_path NOT LIKE 'remote://%' "
        "AND (c.entry_id IS NULL OR c.mtime<>e.mtime) "
        "ORDER BY e.id LIMIT ?2;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, maxSize);
    sqlite3_bind_int(stmt, 2, limit);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        domain::ContentCandidate candidate;
        candidate.entryId = sqlite3_column_int64(stmt, 0);
        candidate.sourceId = sqlite3_column_int64(stmt, 1);
        candidate.mtime = sqlite3_column_int64(stmt, 2);
        candidate.absPath = columnText(stmt, 3);
        out->append(candidate);
    }
    sqlite3_finalize(stmt);
    return true;
}

bool IndexStore::upsertContent(qint64 sourceId, qint64 mtime, const QString &absPath,
                               const QString &text)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || absPath.isEmpty()) {
        return false;
    }
    sqlite3_stmt *lookup = nullptr;
    const QByteArray lookupSql = "SELECT id FROM entries WHERE abs_path=?1;";
    if (sqlite3_prepare_v2(m_db, lookupSql.constData(), -1, &lookup, nullptr) != SQLITE_OK) {
        return false;
    }
    bindText(lookup, 1, absPath);
    qint64 entryId = 0;
    if (sqlite3_step(lookup) == SQLITE_ROW) {
        entryId = sqlite3_column_int64(lookup, 0);
    }
    sqlite3_finalize(lookup);
    if (entryId <= 0) {
        return false;
    }

    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql = "INSERT OR REPLACE INTO content(entry_id,source_id,mtime,text) "
                           "VALUES(?1,?2,?3,?4);";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, entryId);
    sqlite3_bind_int64(stmt, 2, sourceId);
    sqlite3_bind_int64(stmt, 3, mtime);
    bindText(stmt, 4, text);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

QVector<QString> IndexStore::searchContent(const QStringList &terms, int limit) const
{
    QMutexLocker locker(&m_mutex);
    QVector<QString> result;
    if (!m_db || limit <= 0) {
        return result;
    }
    QStringList effective;
    for (const QString &raw : terms) {
        const QString term = raw.trimmed();
        if (!term.isEmpty()) {
            effective.append(term);
        }
    }
    if (effective.isEmpty()) {
        return result;
    }
    QString sql = QStringLiteral("SELECT e.abs_path FROM content c JOIN entries e ON e.id=c.entry_id "
                                 "WHERE ");
    for (int i = 0; i < effective.size(); ++i) {
        if (i > 0) {
            sql += QStringLiteral(" AND ");
        }
        sql += QStringLiteral("c.text LIKE ?%1 ESCAPE '\\'").arg(i + 1);
    }
    sql += QStringLiteral(" LIMIT ?%1;").arg(effective.size() + 1);
    const QByteArray sqlBytes = sql.toUtf8();
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sqlBytes.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return result;
    }
    for (int i = 0; i < effective.size(); ++i) {
        bindText(stmt, i + 1, escapeLikePattern(effective.at(i)));
    }
    sqlite3_bind_int(stmt, effective.size() + 1, limit);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        result.append(columnText(stmt, 0));
    }
    sqlite3_finalize(stmt);
    return result;
}

int IndexStore::contentRowCount() const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db) {
        return 0;
    }
    sqlite3_stmt *stmt = nullptr;
    int count = 0;
    if (sqlite3_prepare_v2(m_db, "SELECT COUNT(*) FROM content;", -1, &stmt, nullptr)
        == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            count = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    return count;
}

bool IndexStore::clearContent()
{
    QMutexLocker locker(&m_mutex);
    if (!m_db) {
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    const bool ok = sqlite3_prepare_v2(m_db, "DELETE FROM content;", -1, &stmt, nullptr)
                        == SQLITE_OK
                    && sqlite3_step(stmt) == SQLITE_DONE;
    if (stmt) {
        sqlite3_finalize(stmt);
    }
    return ok;
}

void IndexStore::deleteContentForPathsLocked(qint64 sourceId, const QString &absPath,
                                             bool prefixTree)
{
    if (!m_db || sourceId <= 0 || absPath.isEmpty()) {
        return;
    }
    sqlite3_stmt *stmt = nullptr;
    if (!prefixTree) {
        const char *sql = "DELETE FROM content WHERE source_id=?1 AND entry_id IN "
                          "(SELECT id FROM entries WHERE source_id=?1 AND abs_path=?2);";
        if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(stmt, 1, sourceId);
            bindText(stmt, 2, absPath);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
        return;
    }
    const QString prefix = absPath + QLatin1Char('/');
    const QString upper = absPath + QLatin1Char('0');
    const char *sql = "DELETE FROM content WHERE source_id=?1 AND entry_id IN "
                      "(SELECT id FROM entries WHERE source_id=?1 AND "
                      "(abs_path=?2 OR (abs_path>=?3 AND abs_path<?4)));";
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return;
    }
    sqlite3_bind_int64(stmt, 1, sourceId);
    bindText(stmt, 2, absPath);
    bindText(stmt, 3, prefix);
    bindText(stmt, 4, upper);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

} // namespace services
} // namespace miaolan
