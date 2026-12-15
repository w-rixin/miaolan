#include "services/search/MemoryIndex.h"

#include "services/search/SearchFilter.h"

#include <QMap>
#include <QSet>
#include <QStringList>

#include <algorithm>

namespace miaolan {
namespace services {

void MemoryIndex::clear()
{
    m_items.clear();
    m_grams.clear();
    m_pathToIndex.clear();
    m_activeCount = 0;
}

void MemoryIndex::putGrams(const QString &text,
                           quint32 itemIndex,
                           QSet<QString> *seen,
                           QHash<QString, QVector<quint32>> *grams)
{
    if (!seen || !grams || text.size() < 2) {
        return;
    }
    for (int i = 0; i + 1 < text.size(); ++i) {
        const QString gram = text.mid(i, 2);
        if (gram.size() != 2 || seen->contains(gram)) {
            continue;
        }
        seen->insert(gram);
        (*grams)[gram].append(itemIndex);
    }
}

void MemoryIndex::rebuild(const QVector<domain::EntryRecord> &entries)
{
    clear();
    m_items.reserve(entries.size());
    for (const domain::EntryRecord &entry : entries) {
        upsert(entry);
    }
}

void MemoryIndex::upsert(const domain::EntryRecord &entry)
{
    if (entry.absPath.isEmpty()) {
        return;
    }

    const auto existing = m_pathToIndex.constFind(entry.absPath);
    if (existing != m_pathToIndex.constEnd()) {
        const int oldIndex = static_cast<int>(existing.value());
        if (!m_items.at(oldIndex).removed) {
            m_items[oldIndex].removed = true;
            --m_activeCount;
        }
    }

    Item item;
    item.id = entry.id;
    item.sourceId = entry.sourceId;
    item.sourceType = entry.sourceType;
    item.name = entry.name;
    item.absPath = entry.absPath;
    item.nameLower = normalizeQuery(entry.name);
    item.extLower = lowerExtensionOf(entry.name);
    item.size = entry.size;
    item.mtime = entry.mtime;
    item.isDir = entry.isDir;

    m_items.append(item);
    const quint32 index = static_cast<quint32>(m_items.size() - 1);
    m_pathToIndex.insert(entry.absPath, index);
    ++m_activeCount;

    QSet<QString> seen;
    putGrams(item.nameLower, index, &seen, &m_grams);
}

void MemoryIndex::removeByPath(const QString &absPath)
{
    if (absPath.isEmpty()) {
        return;
    }
    const auto exact = m_pathToIndex.constFind(absPath);
    if (exact != m_pathToIndex.constEnd()) {
        const int index = static_cast<int>(exact.value());
        if (!m_items.at(index).removed) {
            m_items[index].removed = true;
            --m_activeCount;
        }
        m_pathToIndex.remove(absPath);
    }

    const QString prefix = absPath + QLatin1Char('/');
    QStringList children;
    for (auto it = m_pathToIndex.constBegin(); it != m_pathToIndex.constEnd(); ++it) {
        if (it.key().startsWith(prefix)) {
            children.append(it.key());
        }
    }
    for (const QString &child : children) {
        const int index = static_cast<int>(m_pathToIndex.take(child));
        if (!m_items.at(index).removed) {
            m_items[index].removed = true;
            --m_activeCount;
        }
    }
}

void MemoryIndex::removeBySource(qint64 sourceId)
{
    for (Item &item : m_items) {
        if (!item.removed && item.sourceId == sourceId) {
            item.removed = true;
            m_pathToIndex.remove(item.absPath);
            --m_activeCount;
        }
    }
}

int MemoryIndex::size() const
{
    return m_activeCount;
}

bool MemoryIndex::matchesFilter(const Item &item, const domain::FilterSpec &filter) const
{
    if (filter.filterExtension && !filter.extension.isEmpty()) {
        QString wanted = normalizeQuery(filter.extension);
        if (wanted.startsWith(QLatin1Char('.'))) {
            wanted.remove(0, 1);
        }
        if (item.extLower != wanted) {
            return false;
        }
    }
    if (filter.filterSourceType && item.sourceType != filter.sourceType) {
        return false;
    }
    if (filter.onlyFolders && !item.isDir) {
        return false;
    }
    if (!matchesSearchCategory(item.extLower, item.isDir, filter.typeCategory)) {
        return false;
    }
    if (!filter.pathPrefix.isEmpty()) {
        const QString &prefix = filter.pathPrefix;
        if (item.absPath != prefix
            && !item.absPath.startsWith(prefix + QLatin1Char('/'))) {
            return false;
        }
    }
    if (filter.minSize >= 0 && item.size < filter.minSize) {
        return false;
    }
    if (filter.maxSize >= 0 && item.size > filter.maxSize) {
        return false;
    }
    if (filter.minMtime >= 0 && item.mtime < filter.minMtime) {
        return false;
    }
    if (filter.maxMtime >= 0 && item.mtime > filter.maxMtime) {
        return false;
    }
    return true;
}

QVector<domain::SearchResult> MemoryIndex::search(const QString &query,
                                                  const domain::FilterSpec &filter,
                                                  int limit) const
{
    QVector<domain::SearchResult> result;
    if (limit <= 0 || m_items.isEmpty()) {
        return result;
    }

    // 空格分隔的多个词是“与”关系：每个词都必须出现在文件名中；引号内空格保留。
    const QStringList needles = splitSearchNeedles(normalizeQuery(query));

    QVector<quint32> candidates;
    if (needles.isEmpty()) {
        // 空关键词用于“在此目录下搜索”浏览范围内全部条目。
        candidates.reserve(m_items.size());
        for (quint32 i = 0; i < static_cast<quint32>(m_items.size()); ++i) {
            candidates.append(i);
        }
    } else {
        bool haveCandidates = false;
        for (const QString &needle : needles) {
            QVector<quint32> one;
            if (needle.size() >= 2) {
                const auto it = m_grams.constFind(needle.left(2));
                if (it == m_grams.constEnd()) {
                    return result;
                }
                one = it.value();
            } else {
                one.reserve(m_items.size());
                for (quint32 i = 0; i < static_cast<quint32>(m_items.size()); ++i) {
                    one.append(i);
                }
            }
            if (!haveCandidates || one.size() < candidates.size()) {
                candidates = one;
                haveCandidates = true;
            }
        }
    }

    const QString firstNeedle = needles.isEmpty() ? QString() : needles.first();
    QVector<domain::SearchResult> prefixes;
    QVector<domain::SearchResult> substrings;
    for (quint32 index : candidates) {
        if (index >= static_cast<quint32>(m_items.size())) {
            continue;
        }
        const Item &item = m_items.at(static_cast<int>(index));
        if (item.removed || !matchesFilter(item, filter)) {
            continue;
        }

        bool allMatched = true;
        for (const QString &needle : needles) {
            if (!item.nameLower.contains(needle)) {
                allMatched = false;
                break;
            }
        }
        if (!allMatched) {
            continue;
        }

        domain::SearchResult r;
        r.id = item.id;
        r.sourceId = item.sourceId;
        r.sourceType = item.sourceType;
        r.name = item.name;
        r.absPath = item.absPath;
        r.size = item.size;
        r.mtime = item.mtime;
        r.isDir = item.isDir;
        if (needles.isEmpty() || item.nameLower.startsWith(firstNeedle)) {
            prefixes.append(r);
        } else {
            substrings.append(r);
        }
    }

    const auto less = [](const domain::SearchResult &a, const domain::SearchResult &b) {
        const int byName = a.name.compare(b.name, Qt::CaseInsensitive);
        if (byName != 0) {
            return byName < 0;
        }
        return a.absPath.compare(b.absPath, Qt::CaseInsensitive) < 0;
    };
    std::sort(prefixes.begin(), prefixes.end(), less);
    std::sort(substrings.begin(), substrings.end(), less);

    for (const domain::SearchResult &r : prefixes) {
        result.append(r);
        if (result.size() >= limit) {
            return result;
        }
    }
    for (const domain::SearchResult &r : substrings) {
        result.append(r);
        if (result.size() >= limit) {
            break;
        }
    }
    return result;
}

QVector<domain::SearchResult> MemoryIndex::findDuplicates(const domain::FilterSpec &filter,
                                                          int limit) const
{
    QVector<domain::SearchResult> result;
    if (limit <= 0) {
        return result;
    }

    // 键：文件名（小写）+ 大小；只比较文件，文件夹不参与重复判定。
    QMap<QString, QVector<domain::SearchResult>> groups;
    for (const Item &item : m_items) {
        if (item.removed || item.isDir || !matchesFilter(item, filter)) {
            continue;
        }
        const QString key = item.nameLower + QLatin1Char('\x1F') + QString::number(item.size);
        domain::SearchResult r;
        r.id = item.id;
        r.sourceId = item.sourceId;
        r.sourceType = item.sourceType;
        r.name = item.name;
        r.absPath = item.absPath;
        r.size = item.size;
        r.mtime = item.mtime;
        groups[key].append(r);
    }

    for (auto it = groups.constBegin(); it != groups.constEnd() && result.size() < limit; ++it) {
        if (it.value().size() < 2) {
            continue;
        }
        QVector<domain::SearchResult> group = it.value();
        std::sort(group.begin(), group.end(),
                  [](const domain::SearchResult &a, const domain::SearchResult &b) {
                      return a.absPath.compare(b.absPath, Qt::CaseInsensitive) < 0;
                  });
        for (const domain::SearchResult &r : group) {
            result.append(r);
            if (result.size() >= limit) {
                break;
            }
        }
    }
    return result;
}

} // namespace services
} // namespace miaolan
