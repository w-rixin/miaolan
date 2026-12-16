#include "services/metadata/MetadataStore.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStringList>

#include <sqlite3.h>

namespace miaolan {
namespace services {
namespace {

QString sqliteError(sqlite3 *db)
{
    return db ? QString::fromUtf8(sqlite3_errmsg(db)) : QStringLiteral("数据库未打开");
}

QString encodeTags(const QStringList &tags)
{
    QJsonArray array;
    for (const QString &tag : tags) {
        array.append(tag);
    }
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
}

QStringList decodeTags(const QString &text)
{
    QStringList tags;
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8());
    if (!document.isArray()) {
        return tags;
    }
    const QJsonArray array = document.array();
    for (const QJsonValue &value : array) {
        const QString tag = value.toString();
        if (!tag.isEmpty()) {
            tags.append(tag);
        }
    }
    return tags;
}

int readUserVersion(sqlite3 *db, int *version, QString *error)
{
    sqlite3_stmt *stmt = nullptr;
    const int rc = sqlite3_prepare_v2(db, "PRAGMA user_version;", -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        if (error) {
            *error = sqliteError(db);
        }
        return rc;
    }
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        *version = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return SQLITE_OK;
}

} // namespace

MetadataStore::MetadataStore(const QString &dbPath) : m_dbPath(dbPath)
{
}

MetadataStore::~MetadataStore()
{
    close();
}

int MetadataStore::schemaVersion() const
{
    if (!m_db) {
        return 0;
    }
    int version = 0;
    readUserVersion(m_db, &version, nullptr);
    return version;
}

bool MetadataStore::open(QString *error)
{
    if (m_db) {
        return true;
    }
    if (m_dbPath.isEmpty()) {
        if (error) {
            *error = QStringLiteral("元数据库路径为空");
        }
        return false;
    }
    const QString dir = QFileInfo(m_dbPath).absolutePath();
    if (!dir.isEmpty() && !QDir().mkpath(dir)) {
        if (error) {
            *error = QStringLiteral("无法创建元数据目录：%1").arg(dir);
        }
        return false;
    }
    sqlite3 *db = nullptr;
    const QByteArray encoded = m_dbPath.toUtf8();
    if (sqlite3_open_v2(encoded.constData(), &db,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                        nullptr)
        != SQLITE_OK) {
        if (error) {
            *error = QStringLiteral("无法打开元数据库：%1").arg(sqliteError(db));
        }
        if (db) {
            sqlite3_close(db);
        }
        return false;
    }
    m_db = db;
    if (!ensureSchema(error)) {
        close();
        return false;
    }
    return true;
}

void MetadataStore::close()
{
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
}

bool MetadataStore::ensureSchema(QString *error)
{
    int version = 0;
    if (readUserVersion(m_db, &version, error) != SQLITE_OK) {
        return false;
    }
    if (version > kSchemaVersion) {
        if (error) {
            *error = QStringLiteral("元数据库版本（%1）高于当前程序支持（%2），请升级秒览")
                         .arg(version)
                         .arg(kSchemaVersion);
        }
        return false;
    }
    const char *const schema =
        "CREATE TABLE IF NOT EXISTS metadata ("
        "abs_path TEXT PRIMARY KEY NOT NULL,"
        "tags TEXT NOT NULL DEFAULT '[]',"
        "rating INTEGER NOT NULL DEFAULT 0,"
        "color TEXT NOT NULL DEFAULT '',"
        "description TEXT NOT NULL DEFAULT '',"
        "icon TEXT NOT NULL DEFAULT '',"
        "updated_at INTEGER NOT NULL DEFAULT 0"
        ");";
    char *rawError = nullptr;
    if (sqlite3_exec(m_db, schema, nullptr, nullptr, &rawError) != SQLITE_OK) {
        if (error) {
            *error = QStringLiteral("创建元数据表失败：%1")
                         .arg(QString::fromUtf8(rawError ? rawError : ""));
        }
        if (rawError) {
            sqlite3_free(rawError);
        }
        return false;
    }
    if (version == 1) {
        // 旧库升级：补充文件夹自定义图标列（失败仅当列已存在，可忽略）。
        sqlite3_exec(m_db, "ALTER TABLE metadata ADD COLUMN icon TEXT NOT NULL DEFAULT '';",
                     nullptr, nullptr, nullptr);
    }
    const QString pragma = QStringLiteral("PRAGMA user_version=%1;").arg(kSchemaVersion);
    if (sqlite3_exec(m_db, pragma.toUtf8().constData(), nullptr, nullptr, &rawError)
        != SQLITE_OK) {
        if (error) {
            *error = QStringLiteral("写入元数据库版本失败：%1")
                         .arg(QString::fromUtf8(rawError ? rawError : ""));
        }
        if (rawError) {
            sqlite3_free(rawError);
        }
        return false;
    }
    return true;
}

bool MetadataStore::loadAll(QVector<domain::FileMetadata> *items, QString *error) const
{
    if (!items) {
        return false;
    }
    items->clear();
    if (!m_db) {
        if (error) {
            *error = QStringLiteral("元数据库未打开");
        }
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT abs_path,tags,rating,color,description,icon FROM metadata;", -1,
                           &stmt, nullptr)
        != SQLITE_OK) {
        if (error) {
            *error = sqliteError(m_db);
        }
        return false;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        domain::FileMetadata item;
        item.absPath = QString::fromUtf8(
            reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0)));
        item.tags = decodeTags(QString::fromUtf8(
            reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1))));
        item.rating = sqlite3_column_int(stmt, 2);
        item.color = QString::fromUtf8(
            reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3)));
        item.description = QString::fromUtf8(
            reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4)));
        item.icon = QString::fromUtf8(
            reinterpret_cast<const char *>(sqlite3_column_text(stmt, 5)));
        items->append(item);
    }
    sqlite3_finalize(stmt);
    return true;
}

bool MetadataStore::save(const domain::FileMetadata &item, QString *error)
{
    if (!m_db) {
        if (error) {
            *error = QStringLiteral("元数据库未打开");
        }
        return false;
    }
    if (item.absPath.isEmpty()) {
        if (error) {
            *error = QStringLiteral("路径为空");
        }
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    const char *const sql =
        "INSERT OR REPLACE INTO metadata(abs_path,tags,rating,color,description,icon,updated_at)"
        " VALUES(?,?,?,?,?,?,?);";
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        if (error) {
            *error = sqliteError(m_db);
        }
        return false;
    }
    const QByteArray path = item.absPath.toUtf8();
    const QByteArray tags = encodeTags(item.tags).toUtf8();
    const QByteArray color = item.color.toUtf8();
    const QByteArray description = item.description.toUtf8();
    const QByteArray icon = item.icon.toUtf8();
    sqlite3_bind_text(stmt, 1, path.constData(), path.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, tags.constData(), tags.size(), SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, item.rating);
    sqlite3_bind_text(stmt, 4, color.constData(), color.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, description.constData(), description.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, icon.constData(), icon.size(), SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 7, QDateTime::currentSecsSinceEpoch());
    const int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        if (error) {
            *error = sqliteError(m_db);
        }
        return false;
    }
    return true;
}

bool MetadataStore::remove(const QString &absPath, QString *error)
{
    if (!m_db) {
        if (error) {
            *error = QStringLiteral("元数据库未打开");
        }
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM metadata WHERE abs_path=?;", -1, &stmt, nullptr)
        != SQLITE_OK) {
        if (error) {
            *error = sqliteError(m_db);
        }
        return false;
    }
    const QByteArray path = absPath.toUtf8();
    sqlite3_bind_text(stmt, 1, path.constData(), path.size(), SQLITE_TRANSIENT);
    const int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        if (error) {
            *error = sqliteError(m_db);
        }
        return false;
    }
    return true;
}

} // namespace services
} // namespace miaolan
