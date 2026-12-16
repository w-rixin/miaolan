#pragma once

#include "domain/SearchModels.h"

#include <QMutex>
#include <QObject>
#include <QString>
#include <QVector>

struct sqlite3;

namespace miaolan {
namespace services {

// 快速检索 SQLite 索引库（移植自秒搜，仅本地源）：
// sources / entries / changes 三表 + WAL；schema 版本记录在 PRAGMA user_version。
// 所有公有方法线程安全（内部互斥 + SQLITE_OPEN_FULLMUTEX）。
class IndexStore : public QObject
{
    Q_OBJECT

public:
    static constexpr int kSchemaVersion = 2;

    explicit IndexStore(const QString &dbPath, QObject *parent = nullptr);
    ~IndexStore() override;

    bool open(QString *error = nullptr);
    void close();
    bool isOpen() const;
    int schemaVersion() const;
    QString dbPath() const;

    qint64 ensureSource(const domain::SourceRecord &source);
    // 按主键更新数据源根目录、启用状态、最后同步时间与状态说明。
    bool updateSource(const domain::SourceRecord &source);
    bool loadSources(QVector<domain::SourceRecord> *out, QString *error = nullptr) const;
    bool deleteSource(qint64 sourceId);
    bool deleteSourceByRoot(const QString &root);

    bool beginTransaction();
    bool commitTransaction();
    bool rollbackTransaction();

    // 写入条目；变更会追加到 changes 日志供内存索引增量同步。
    bool upsertEntry(const domain::EntryRecord &entry);
    // 仅当 size/mtime 变化（或不存在）时写入；changed 返回是否发生变更。
    bool upsertEntryIfChanged(const domain::EntryRecord &entry, bool *changed = nullptr);
    bool deleteEntryByPath(qint64 sourceId, const QString &absPath);
    // 删除路径及其前缀子树（目录被删除/移走时清理遗留的子条目）。
    bool deleteEntryTree(qint64 sourceId, const QString &absPath);
    bool deleteEntriesBySource(qint64 sourceId);

    bool loadEntries(QVector<domain::EntryRecord> *out, QString *error = nullptr) const;
    bool loadEntriesBySource(qint64 sourceId, QVector<domain::EntryRecord> *out) const;
    // 仅取指定目录的直接子条目（按路径范围查询后过滤层级）。
    bool loadChildEntries(qint64 sourceId, const QString &dirPath,
                          QVector<domain::EntryRecord> *out) const;
    bool loadEntryByPath(const QString &absPath, domain::EntryRecord *out) const;

    qint64 lastChangeSeq() const;
    bool loadChangesSince(qint64 seq, QVector<domain::ChangeRecord> *out) const;
    bool pruneChangesBefore(qint64 seq);

    // 文本内容索引（v2 新增 content 表）：
    // 待索引的本地文件（非远程伪路径、非目录、大小不超上限，且尚无内容或 mtime 已变化）。
    bool loadContentCandidates(qint64 maxSize, QVector<domain::ContentCandidate> *out,
                               int limit = 5000) const;
    // 写入/覆盖单个条目的文本内容（content 行以 entry_id 关联条目）。
    bool upsertContent(qint64 sourceId, qint64 mtime, const QString &absPath, const QString &text);
    // 按关键词（AND，大小写不敏感的 ASCII 子串）检索内容，返回匹配条目的 absPath（最多 limit 条）。
    QVector<QString> searchContent(const QStringList &terms, int limit) const;
    int contentRowCount() const;
    bool clearContent();

private:
    bool exec(const QString &sql, QString *error = nullptr);
    bool createSchema(QString *error);
    qint64 findEntryIdByPathLocked(const QString &absPath) const;
    void appendChangeLocked(domain::ChangeOp op, qint64 sourceId, const QString &absPath);
    bool writeEntryLocked(const domain::EntryRecord &entry, bool updateExisting, qint64 existingId);
    // 删除条目时同步清理关联的内容行（需已持有 m_mutex，且条目仍存在）。
    void deleteContentForPathsLocked(qint64 sourceId, const QString &absPath, bool prefixTree);

    QString m_dbPath;
    sqlite3 *m_db = nullptr;
    mutable QMutex m_mutex;
    int m_schemaVersion = 0;
};

} // namespace services
} // namespace miaolan
