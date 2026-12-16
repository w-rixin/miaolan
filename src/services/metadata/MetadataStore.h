#pragma once

#include "domain/FileMetadata.h"

#include <QString>
#include <QVector>

struct sqlite3;

namespace miaolan {
namespace services {

// 元数据持久化（SQLite）：dataBase/metadata.db 的轻薄 C API 封装，只负责读写不负责缓存。
// 表 metadata(abs_path 主键, tags JSON 数组, rating, color, description, icon, updated_at)。
class MetadataStore
{
public:
    static constexpr int kSchemaVersion = 2;

    explicit MetadataStore(const QString &dbPath);
    ~MetadataStore();

    bool open(QString *error = nullptr);
    void close();
    bool isOpen() const { return m_db != nullptr; }
    QString dbPath() const { return m_dbPath; }
    int schemaVersion() const;

    bool loadAll(QVector<domain::FileMetadata> *items, QString *error = nullptr) const;
    bool save(const domain::FileMetadata &item, QString *error = nullptr);
    bool remove(const QString &absPath, QString *error = nullptr);

private:
    MetadataStore(const MetadataStore &) = delete;
    MetadataStore &operator=(const MetadataStore &) = delete;

    bool ensureSchema(QString *error);

    QString m_dbPath;
    sqlite3 *m_db = nullptr;
};

} // namespace services
} // namespace miaolan
