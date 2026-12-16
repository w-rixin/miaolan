#include "services/search/IndexStore.h"

#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>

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

domain::SourceType sourceTypeFromInt(int value)
{
    return value == static_cast<int>(domain::SourceType::Ftp) ? domain::SourceType::Ftp
                                                              : domain::SourceType::Local;
}

} // namespace

IndexStore::IndexStore(const QString &dbPath, QObject *parent)
    : QObject(parent), m_dbPath(dbPath)
{
}

IndexStore::~IndexStore()
{
    close();
}

QString IndexStore::dbPath() const
{
    return m_dbPath;
}

bool IndexStore::isOpen() const
{
    QMutexLocker locker(&m_mutex);
    return m_db != nullptr;
}

int IndexStore::schemaVersion() const
{
    QMutexLocker locker(&m_mutex);
    return m_schemaVersion;
}

bool IndexStore::open(QString *error)
{
    QMutexLocker locker(&m_mutex);
    if (m_db) {
        return true;
    }

    const QFileInfo info(m_dbPath);
    const QString dir = info.absolutePath();
    if (!dir.isEmpty() && !QDir().mkpath(dir)) {
        if (error) {
            *error = QStringLiteral("无法创建索引目录: %1").arg(dir);
        }
        return false;
    }

    const QByteArray encoded = m_dbPath.toUtf8();
    const int rc = sqlite3_open_v2(encoded.constData(), &m_db,
                                   SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE
                                       | SQLITE_OPEN_FULLMUTEX,
                                   nullptr);
    if (rc != SQLITE_OK) {
        if (error) {
            *error = QStringLiteral("打开索引库失败: %1")
                         .arg(m_db ? QString::fromUtf8(sqlite3_errmsg(m_db))
                                   : QStringLiteral("未知错误"));
        }
        if (m_db) {
            sqlite3_close(m_db);
            m_db = nullptr;
        }
        return false;
    }

    exec(QStringLiteral("PRAGMA journal_mode=WAL;"), nullptr);
    exec(QStringLiteral("PRAGMA synchronous=NORMAL;"), nullptr);
    exec(QStringLiteral("PRAGMA foreign_keys=ON;"), nullptr);
    return createSchema(error);
}

void IndexStore::close()
{
    QMutexLocker locker(&m_mutex);
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
    m_schemaVersion = 0;
}

bool IndexStore::exec(const QString &sql, QString *error)
{
    if (!m_db) {
        if (error) {
            *error = QStringLiteral("索引库未打开");
        }
        return false;
    }
    char *message = nullptr;
    const QByteArray bytes = sql.toUtf8();
    const int rc = sqlite3_exec(m_db, bytes.constData(), nullptr, nullptr, &message);
    if (rc != SQLITE_OK) {
        if (error) {
            *error = QString::fromUtf8(message ? message : "未知 SQL 错误");
        }
        sqlite3_free(message);
        return false;
    }
    sqlite3_free(message);
    return true;
}

bool IndexStore::createSchema(QString *error)
{
    int version = 0;
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, "PRAGMA user_version;", -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            version = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    if (version > kSchemaVersion) {
        if (error) {
            *error = QStringLiteral("索引库版本（%1）高于当前程序支持（%2），请升级程序或重建索引")
                         .arg(version)
                         .arg(kSchemaVersion);
        }
        return false;
    }

    const QString sql = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS sources ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "type INTEGER NOT NULL DEFAULT 0,"
        "uri TEXT NOT NULL UNIQUE,"
        "root TEXT NOT NULL,"
        "enabled INTEGER NOT NULL DEFAULT 1,"
        "last_sync INTEGER NOT NULL DEFAULT 0,"
        "status TEXT NOT NULL DEFAULT ''"
        ");"
        "CREATE TABLE IF NOT EXISTS entries ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "source_id INTEGER NOT NULL,"
        "source_type INTEGER NOT NULL DEFAULT 0,"
        "parent_id INTEGER NOT NULL DEFAULT 0,"
        "name TEXT NOT NULL,"
        "rel_path TEXT NOT NULL,"
        "abs_path TEXT NOT NULL UNIQUE,"
        "size INTEGER NOT NULL DEFAULT 0,"
        "mtime INTEGER NOT NULL DEFAULT 0,"
        "is_dir INTEGER NOT NULL DEFAULT 0"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_entries_source ON entries(source_id);"
        "CREATE INDEX IF NOT EXISTS idx_entries_parent ON entries(parent_id);"
        "CREATE INDEX IF NOT EXISTS idx_entries_name ON entries(name);"
        "CREATE TABLE IF NOT EXISTS changes ("
        "seq INTEGER PRIMARY KEY AUTOINCREMENT,"
        "op INTEGER NOT NULL,"
        "source_id INTEGER NOT NULL,"
        "abs_path TEXT NOT NULL DEFAULT ''"
        ");"
        "CREATE TABLE IF NOT EXISTS content ("
        "entry_id INTEGER PRIMARY KEY,"
        "source_id INTEGER NOT NULL,"
        "mtime INTEGER NOT NULL DEFAULT 0,"
        "text TEXT NOT NULL"
        ");");
    if (!exec(sql, error)) {
        return false;
    }
    if (version < kSchemaVersion) {
        if (!exec(QStringLiteral("PRAGMA user_version=%1;").arg(kSchemaVersion), error)) {
            return false;
        }
    }
    m_schemaVersion = kSchemaVersion;
    return true;
}

qint64 IndexStore::ensureSource(const domain::SourceRecord &source)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db) {
        return 0;
    }

    sqlite3_stmt *stmt = nullptr;
    const QByteArray selectSql = "SELECT id FROM sources WHERE uri=?1;";
    if (sqlite3_prepare_v2(m_db, selectSql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return 0;
    }
    bindText(stmt, 1, source.uri);
    qint64 id = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        id = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
    if (id > 0) {
        return id;
    }

    const QByteArray insertSql =
        "INSERT INTO sources(type,uri,root,enabled,last_sync,status) VALUES(?1,?2,?3,?4,?5,?6);";
    if (sqlite3_prepare_v2(m_db, insertSql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, static_cast<int>(source.type));
    bindText(stmt, 2, source.uri);
    bindText(stmt, 3, source.root);
    sqlite3_bind_int(stmt, 4, source.enabled ? 1 : 0);
    sqlite3_bind_int64(stmt, 5, source.lastSync);
    bindText(stmt, 6, source.status);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return 0;
    }
    sqlite3_finalize(stmt);
    return sqlite3_last_insert_rowid(m_db);
}

bool IndexStore::loadSources(QVector<domain::SourceRecord> *out, QString *error) const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || !out) {
        return false;
    }
    out->clear();

    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql =
        "SELECT id,type,uri,root,enabled,last_sync,status FROM sources ORDER BY id;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        if (error) {
            *error = QString::fromUtf8(sqlite3_errmsg(m_db));
        }
        return false;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        domain::SourceRecord source;
        source.id = sqlite3_column_int64(stmt, 0);
        source.type = sourceTypeFromInt(sqlite3_column_int(stmt, 1));
        source.uri = columnText(stmt, 2);
        source.root = columnText(stmt, 3);
        source.enabled = sqlite3_column_int(stmt, 4) != 0;
        source.lastSync = sqlite3_column_int64(stmt, 5);
        source.status = columnText(stmt, 6);
        out->append(source);
    }
    sqlite3_finalize(stmt);
    return true;
}

bool IndexStore::deleteSource(qint64 sourceId)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || sourceId <= 0) {
        return false;
    }
    bool ok = true;
    const char *statements[] = {
        "DELETE FROM content WHERE source_id=?1;",
        "DELETE FROM entries WHERE source_id=?1;",
        "DELETE FROM sources WHERE id=?1;"
    };
    for (const char *sql : statements) {
        sqlite3_stmt *stmt = nullptr;
        if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            ok = false;
            continue;
        }
        sqlite3_bind_int64(stmt, 1, sourceId);
        ok = sqlite3_step(stmt) == SQLITE_DONE && ok;
        sqlite3_finalize(stmt);
    }
    if (ok) {
        appendChangeLocked(domain::ChangeOp::RemoveSource, sourceId, QString());
    }
    return ok;
}

bool IndexStore::deleteSourceByRoot(const QString &root)
{
    if (root.isEmpty()) {
        return false;
    }
    QVector<qint64> ids;
    {
        QMutexLocker locker(&m_mutex);
        if (!m_db) {
            return false;
        }
        sqlite3_stmt *stmt = nullptr;
        const QByteArray sql = "SELECT id FROM sources WHERE type=0 AND root=?1;";
        if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) == SQLITE_OK) {
            bindText(stmt, 1, root);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                ids.append(sqlite3_column_int64(stmt, 0));
            }
            sqlite3_finalize(stmt);
        }
    }
    bool ok = true;
    for (qint64 id : ids) {
        ok = deleteSource(id) && ok;
    }
    return ok;
}

bool IndexStore::beginTransaction()
{
    QMutexLocker locker(&m_mutex);
    return m_db && exec(QStringLiteral("BEGIN IMMEDIATE;"), nullptr);
}

bool IndexStore::commitTransaction()
{
    QMutexLocker locker(&m_mutex);
    return m_db && exec(QStringLiteral("COMMIT;"), nullptr);
}

bool IndexStore::rollbackTransaction()
{
    QMutexLocker locker(&m_mutex);
    return m_db && exec(QStringLiteral("ROLLBACK;"), nullptr);
}

qint64 IndexStore::lastChangeSeq() const
{
    QMutexLocker locker(&m_mutex);
    if (!m_db) {
        return 0;
    }
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql = "SELECT COALESCE(MAX(seq),0) FROM changes;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return 0;
    }
    qint64 seq = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        seq = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return seq;
}

bool IndexStore::pruneChangesBefore(qint64 seq)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db) {
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    const QByteArray sql = "DELETE FROM changes WHERE seq<=?1;";
    if (sqlite3_prepare_v2(m_db, sql.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_int64(stmt, 1, seq);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

} // namespace services
} // namespace miaolan
