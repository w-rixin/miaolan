#include "services/browse/FileViewOrder.h"

#include "domain/FileMetadata.h"
#include "domain/FileTypes.h"
#include "infra/NameFilter.h"
#include "infra/PathUtils.h"
#include "services/search/SearchFilter.h"

#include <QVector>
#include <algorithm>
#include <array>
#include <functional>

namespace miaolan {
namespace services {
namespace {

int compareNoCase(const QString &a, const QString &b)
{
    return QString::compare(a, b, Qt::CaseInsensitive);
}

int compareExact(const QString &a, const QString &b)
{
    const int result = QString::compare(a, b, Qt::CaseSensitive);
    return result < 0 ? -1 : (result > 0 ? 1 : 0);
}

int compareByField(const domain::FileEntry &a, const domain::FileEntry &b,
                   domain::SortField field)
{
    switch (field) {
    case domain::SortField::Size:
        if (a.size != b.size) {
            return a.size < b.size ? -1 : 1;
        }
        break;
    case domain::SortField::Modified:
        if (a.modifiedSecs != b.modifiedSecs) {
            return a.modifiedSecs < b.modifiedSecs ? -1 : 1;
        }
        break;
    case domain::SortField::Type: {
        const int rankA = domain::kindRank(domain::kindOf(a));
        const int rankB = domain::kindRank(domain::kindOf(b));
        if (rankA != rankB) {
            return rankA < rankB ? -1 : 1;
        }
        const int byType = compareNoCase(domain::typeDescription(a), domain::typeDescription(b));
        if (byType != 0) {
            return byType;
        }
        break;
    }
    case domain::SortField::Name:
        break;
    }
    return compareNoCase(a.name, b.name);
}

bool entryMatches(const domain::FileEntry &entry, const domain::TabState &state)
{
    if (!state.showHidden && entry.isHidden) {
        return false;
    }
    if (!state.typeFilter.isEmpty()
        && !matchesSearchCategory(lowerExtensionOf(entry.name), entry.isDir,
                                  state.typeFilter)) {
        return false;
    }
    return infra::matchesNameFilter(entry.name, state.quickFilter);
}

} // namespace

using ExtraAccept = std::function<bool(int, const domain::FileEntry &)>;

domain::ViewOrder buildViewOrderImpl(const QList<domain::FileEntry> &entries,
                                     const domain::TabState &state,
                                     const ExtraAccept &extraAccept)
{
    domain::ViewOrder view;

    QVector<int> filtered;
    filtered.reserve(entries.size());
    for (int i = 0; i < entries.size(); ++i) {
        if (entryMatches(entries.at(i), state)
            && (!extraAccept || extraAccept(i, entries.at(i)))) {
            filtered.append(i);
        }
    }

    const domain::SortField field = state.sortField;
    const bool descending = state.sortOrder == domain::SortOrder::Descending;
    std::stable_sort(filtered.begin(), filtered.end(), [&](int leftIndex, int rightIndex) {
        const domain::FileEntry &left = entries.at(leftIndex);
        const domain::FileEntry &right = entries.at(rightIndex);
        if (left.isDir != right.isDir) {
            return left.isDir;
        }
        int result = compareByField(left, right, field);
        if (descending) {
            result = -result;
        }
        if (result != 0) {
            return result < 0;
        }
        return compareExact(left.name, right.name) < 0;
    });

    if (state.groupBy == domain::GroupBy::Kind) {
        std::array<QVector<int>, 7> buckets;
        for (int index : filtered) {
            const int rank = domain::kindRank(domain::kindOf(entries.at(index)));
            buckets.at(static_cast<std::size_t>(rank)).append(index);
        }
        view.order.reserve(filtered.size());
        for (std::size_t rank = 0; rank < buckets.size(); ++rank) {
            const QVector<int> &bucket = buckets.at(rank);
            if (bucket.isEmpty()) {
                continue;
            }
            const int begin = view.order.size();
            view.order += bucket;
            domain::ViewGroup group;
            group.title = domain::kindTitle(static_cast<domain::FileKind>(rank));
            group.begin = begin;
            group.end = view.order.size();
            view.groups.append(group);
        }
    } else {
        view.order = filtered;
        domain::ViewGroup group;
        group.begin = 0;
        group.end = view.order.size();
        view.groups.append(group);
    }
    return view;
}

domain::ViewOrder buildViewOrder(const QList<domain::FileEntry> &entries,
                                 const domain::TabState &state)
{
    return buildViewOrderImpl(entries, state, ExtraAccept());
}

domain::ViewOrder buildViewOrder(
    const QList<domain::FileEntry> &entries, const domain::TabState &state,
    const QHash<QString, domain::FileMetadata> &metadata, const QString &directoryPath)
{
    const bool anyFilter = state.starOnly || !state.colorFilter.isEmpty()
                           || !state.tagFilter.isEmpty();
    if (!anyFilter) {
        return buildViewOrderImpl(entries, state, ExtraAccept());
    }
    const ExtraAccept accept = [&metadata, &state, &directoryPath](
                                   int, const domain::FileEntry &entry) {
        const QString absPath = path::child(directoryPath, entry.name);
        const auto it = metadata.constFind(absPath);
        if (it == metadata.constEnd()) {
            return false;
        }
        const domain::FileMetadata &meta = it.value();
        if (state.starOnly && meta.rating < 1) {
            return false;
        }
        if (!state.colorFilter.isEmpty() && meta.color != state.colorFilter) {
            return false;
        }
        if (!state.tagFilter.isEmpty() && !meta.tags.contains(state.tagFilter)) {
            return false;
        }
        return true;
    };
    return buildViewOrderImpl(entries, state, accept);
}

} // namespace services
} // namespace miaolan
