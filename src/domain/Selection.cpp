#include "domain/Selection.h"

#include <QSet>

namespace miaolan {
namespace domain {

QStringList intersectExisting(const QStringList &selected, const QStringList &existingNames)
{
    QSet<QString> existing;
    for (const QString &name : existingNames) {
        existing.insert(name);
    }
    QStringList result;
    result.reserve(selected.size());
    for (const QString &name : selected) {
        if (existing.contains(name) && !result.contains(name)) {
            result.append(name);
        }
    }
    return result;
}

QStringList invertSelection(const QStringList &visibleNames, const QStringList &selected)
{
    QSet<QString> selectedSet;
    for (const QString &name : selected) {
        selectedSet.insert(name);
    }
    QStringList result;
    result.reserve(visibleNames.size());
    for (const QString &name : visibleNames) {
        if (!selectedSet.contains(name)) {
            result.append(name);
        }
    }
    return result;
}

} // namespace domain
} // namespace miaolan
