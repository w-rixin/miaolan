#include "services/search/SearchEngine.h"

#include "services/search/IndexStore.h"
#include "services/search/SearchFilter.h"

#include <QSet>

namespace miaolan {
namespace services {

SearchEngine::SearchEngine(IndexStore *store)
    : m_store(store)
{
}

void SearchEngine::setStore(IndexStore *store)
{
    m_store = store;
    m_memory.clear();
    m_lastChangeSeq = 0;
}

void SearchEngine::clear()
{
    m_memory.clear();
    m_lastChangeSeq = 0;
}

bool SearchEngine::rebuild(QString *error)
{
    if (!m_store || !m_store->isOpen()) {
        if (error) {
            *error = QStringLiteral("索引库未初始化");
        }
        return false;
    }
    QVector<domain::EntryRecord> entries;
    if (!m_store->loadEntries(&entries, error)) {
        return false;
    }
    m_memory.rebuild(entries);
    m_lastChangeSeq = m_store->lastChangeSeq();
    // 已全部载入内存，历史变更日志可以清掉，避免表无限增长。
    m_store->pruneChangesBefore(m_lastChangeSeq);
    return true;
}

bool SearchEngine::syncChanges(QString *error)
{
    if (!m_store || !m_store->isOpen()) {
        if (error) {
            *error = QStringLiteral("索引库未初始化");
        }
        return false;
    }

    QVector<domain::ChangeRecord> changes;
    const qint64 from = m_lastChangeSeq;
    if (!m_store->loadChangesSince(from, &changes)) {
        if (error) {
            *error = QStringLiteral("读取索引变更失败");
        }
        return false;
    }
    if (changes.isEmpty()) {
        return true;
    }

    for (const domain::ChangeRecord &change : changes) {
        switch (change.op) {
        case domain::ChangeOp::Upsert: {
            domain::EntryRecord entry;
            if (m_store->loadEntryByPath(change.absPath, &entry)) {
                m_memory.upsert(entry);
            } else {
                m_memory.removeByPath(change.absPath);
            }
            break;
        }
        case domain::ChangeOp::RemovePath:
            m_memory.removeByPath(change.absPath);
            break;
        case domain::ChangeOp::RemoveSource:
            m_memory.removeBySource(change.sourceId);
            break;
        }
        m_lastChangeSeq = change.seq;
    }

    // 变更日志长期不清理会无限增长；单次同步积压过多时做一次完整重建。
    if (m_lastChangeSeq - from > 20000) {
        return rebuild(error);
    }
    m_store->pruneChangesBefore(m_lastChangeSeq);
    return true;
}

QVector<domain::SearchResult> SearchEngine::search(const QString &query,
                                                   const domain::FilterSpec &filter,
                                                   int limit) const
{
    QVector<domain::SearchResult> result = m_memory.search(query, filter, limit);
    if (!filter.searchContent || !m_store || !m_store->isOpen() || limit <= 0) {
        return result;
    }
    const QStringList terms = splitSearchNeedles(normalizeQuery(query));
    if (terms.isEmpty()) {
        return result;
    }
    const QVector<QString> contentPaths = m_store->searchContent(terms, limit);
    if (contentPaths.isEmpty()) {
        return result;
    }
    QStringList pathList;
    pathList.reserve(contentPaths.size());
    for (const QString &path : contentPaths) {
        pathList.append(path);
    }
    QSet<QString> seen;
    seen.reserve(result.size());
    for (const domain::SearchResult &item : result) {
        seen.insert(item.absPath);
    }
    const QVector<domain::SearchResult> contentResults =
        m_memory.resultsForPaths(pathList, filter, limit);
    for (const domain::SearchResult &item : contentResults) {
        if (result.size() >= limit) {
            break;
        }
        if (seen.contains(item.absPath)) {
            continue;
        }
        seen.insert(item.absPath);
        result.append(item);
    }
    return result;
}

QVector<domain::SearchResult> SearchEngine::findDuplicates(const domain::FilterSpec &filter,
                                                           int limit) const
{
    return m_memory.findDuplicates(filter, limit);
}

int SearchEngine::indexedCount() const
{
    return m_memory.size();
}

} // namespace services
} // namespace miaolan
