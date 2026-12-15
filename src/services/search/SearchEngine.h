#pragma once

#include "domain/SearchModels.h"
#include "services/search/MemoryIndex.h"

#include <QString>
#include <QVector>

namespace miaolan {
namespace services {

class IndexStore;

// 检索内核（移植自秒搜）：持有内存索引，负责从 SQLite 载入、按变更日志增量同步、执行查询。
// 非线程安全：SearchService 在互斥锁保护下跨线程调用。
class SearchEngine
{
public:
    explicit SearchEngine(IndexStore *store = nullptr);

    void setStore(IndexStore *store);

    bool rebuild(QString *error = nullptr);
    bool syncChanges(QString *error = nullptr);

    QVector<domain::SearchResult> search(const QString &query, const domain::FilterSpec &filter,
                                         int limit = 5000) const;
    QVector<domain::SearchResult> findDuplicates(const domain::FilterSpec &filter,
                                                 int limit = 20000) const;
    int indexedCount() const;
    void clear();

private:
    IndexStore *m_store = nullptr;
    MemoryIndex m_memory;
    qint64 m_lastChangeSeq = 0;
};

} // namespace services
} // namespace miaolan
