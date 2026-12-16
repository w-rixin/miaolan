#pragma once

#include "domain/SearchModels.h"

#include <QHash>
#include <QSet>
#include <QString>
#include <QVector>
#include <QtGlobal>

namespace miaolan {
namespace services {

// 内存文件名索引（移植自秒搜）：只索引文件名，不索引完整路径与内容。
// 使用二元组倒排表缩小候选集，前缀匹配优先返回；非线程安全，调用方负责加锁。
class MemoryIndex
{
public:
    void rebuild(const QVector<domain::EntryRecord> &entries);
    void upsert(const domain::EntryRecord &entry);
    // 移除指定路径；若它是目录，连同此前缀下的子树一并移除（目录改名/删除后的遗留条目）。
    void removeByPath(const QString &absPath);
    void removeBySource(qint64 sourceId);
    void clear();
    int size() const;

    QVector<domain::SearchResult> search(const QString &query,
                                         const domain::FilterSpec &filter,
                                         int limit) const;
    // 按给定路径顺序返回匹配筛选条件的文件结果（内容检索命中项合并用，保持路径顺序）。
    QVector<domain::SearchResult> resultsForPaths(const QStringList &paths,
                                                  const domain::FilterSpec &filter,
                                                  int limit) const;

    // 按“文件名 + 大小”分组，返回所有重复项（每组至少两项）。
    QVector<domain::SearchResult> findDuplicates(const domain::FilterSpec &filter, int limit) const;

private:
    struct Item {
        qint64 id = 0;
        qint64 sourceId = 0;
        domain::SourceType sourceType = domain::SourceType::Local;
        QString name;
        QString absPath;
        QString nameLower;
        QString extLower;
        qint64 size = 0;
        qint64 mtime = 0;
        bool isDir = false;
        bool removed = false;
    };

    static void putGrams(const QString &text,
                         quint32 itemIndex,
                         QSet<QString> *seen,
                         QHash<QString, QVector<quint32>> *grams);

    QVector<Item> m_items;
    QHash<QString, QVector<quint32>> m_grams;
    QHash<QString, quint32> m_pathToIndex;
    int m_activeCount = 0;
};

} // namespace services
} // namespace miaolan
