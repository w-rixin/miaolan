#include "services/search/IndexStore.h"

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

} // namespace

bool IndexStore::updateSource(const domain::SourceRecord &source)
{
    QMutexLocker locker(&m_mutex);
    if (!m_db || source.id <= 0 || source.uri.isEmpty()) {
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    const char *sql =
        "UPDATE sources SET root=?1,enabled=?2,last_sync=?3,status=?4 WHERE id=?5;";
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    bindText(stmt, 1, source.root);
    sqlite3_bind_int(stmt, 2, source.enabled ? 1 : 0);
    sqlite3_bind_int64(stmt, 3, source.lastSync);
    bindText(stmt, 4, source.status);
    sqlite3_bind_int64(stmt, 5, source.id);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

} // namespace services
} // namespace miaolan
