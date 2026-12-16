#include "commands/PaneController.h"

#include "domain/Selection.h"
#include "infra/NameFilter.h"
#include "infra/PathUtils.h"

#include <QSet>

namespace miaolan {
namespace commands {
namespace {

bool sameNameSet(const QStringList &left, const QStringList &right)
{
    if (left.size() != right.size()) {
        return false;
    }
    QSet<QString> set;
    for (const QString &name : left) {
        set.insert(name);
    }
    for (const QString &name : right) {
        if (!set.contains(name)) {
            return false;
        }
    }
    return true;
}

// 扩展名小写形式（不含点）；无扩展名或隐藏文件（如 .bashrc）返回空串。
QString lowerExtension(const QString &name)
{
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot == name.size() - 1) {
        return QString();
    }
    return name.mid(dot + 1).toLower();
}

} // namespace

QStringList PaneController::visibleNames() const
{
    QStringList names;
    names.reserve(m_order.order.size());
    for (int entryIndex : m_order.order) {
        if (entryIndex >= 0 && entryIndex < m_entries.size()) {
            names.append(m_entries.at(entryIndex).name);
        }
    }
    return names;
}

QStringList PaneController::selectedPaths() const
{
    QStringList paths;
    const QString dir = currentTab().path;
    if (dir.isEmpty()) {
        return paths;
    }
    for (const domain::FileEntry &entry : m_entries) {
        if (m_selectedNames.contains(entry.name)) {
            paths.append(path::child(dir, entry.name));
        }
    }
    return paths;
}

void PaneController::setSelectedNames(const QStringList &names)
{
    QSet<QString> existing;
    for (const domain::FileEntry &entry : m_entries) {
        existing.insert(entry.name);
    }
    QStringList filtered;
    filtered.reserve(names.size());
    for (const QString &name : names) {
        if (existing.contains(name) && !filtered.contains(name)) {
            filtered.append(name);
        }
    }
    if (sameNameSet(filtered, m_selectedNames)) {
        return;
    }
    m_selectedNames = filtered;
    emit selectionChanged();
}

void PaneController::selectAll()
{
    const QStringList visible = visibleNames();
    if (sameNameSet(visible, m_selectedNames)) {
        return;
    }
    m_selectedNames = visible;
    emit selectionChanged();
}

void PaneController::clearSelection()
{
    if (m_selectedNames.isEmpty()) {
        return;
    }
    m_selectedNames.clear();
    emit selectionChanged();
}

void PaneController::invertSelection()
{
    const QStringList inverted = domain::invertSelection(visibleNames(), m_selectedNames);
    if (sameNameSet(inverted, m_selectedNames)) {
        return;
    }
    m_selectedNames = inverted;
    emit selectionChanged();
}

void PaneController::selectByPattern(const QString &pattern)
{
    const QString trimmed = pattern.trimmed();
    if (trimmed.isEmpty()) {
        clearSelection();
        return;
    }
    QStringList matched;
    for (const QString &name : visibleNames()) {
        if (infra::matchesNameFilter(name, trimmed)) {
            matched.append(name);
        }
    }
    if (sameNameSet(matched, m_selectedNames)) {
        return;
    }
    m_selectedNames = matched;
    emit selectionChanged();
}

void PaneController::selectSameType()
{
    if (m_selectedNames.isEmpty()) {
        return;
    }
    const QString anchorName = m_selectedNames.first();
    const domain::FileEntry *anchor = nullptr;
    for (const domain::FileEntry &entry : m_entries) {
        if (entry.name == anchorName) {
            anchor = &entry;
            break;
        }
    }
    if (!anchor) {
        return;
    }
    const bool byDir = anchor->isDir;
    const QString anchorExt = byDir ? QString() : lowerExtension(anchor->name);
    if (!byDir && anchorExt.isEmpty()) {
        return; // 无扩展名文件没有同类可扩选
    }
    QSet<QString> sameType;
    for (const domain::FileEntry &entry : m_entries) {
        if (byDir ? entry.isDir : (!entry.isDir && lowerExtension(entry.name) == anchorExt)) {
            sameType.insert(entry.name);
        }
    }
    QStringList matched;
    for (const QString &name : visibleNames()) {
        if (sameType.contains(name)) {
            matched.append(name);
        }
    }
    if (sameNameSet(matched, m_selectedNames)) {
        return;
    }
    m_selectedNames = matched;
    emit selectionChanged();
}

QString PaneController::parentDirectory(const QString &absPath)
{
    const int slash = absPath.lastIndexOf(QLatin1Char('/'));
    if (slash < 0) {
        return QString();
    }
    if (slash == 0) {
        return QStringLiteral("/");
    }
    return absPath.left(slash);
}

bool PaneController::revealPath(const QString &absPath)
{
    const QString cleaned = path::clean(absPath);
    if (cleaned.isEmpty()) {
        return false;
    }
    const QString parent = parentDirectory(cleaned);
    const QString name = path::displayName(cleaned);
    if (parent.isEmpty() || name.isEmpty()) {
        return false;
    }
    if (currentTab().path == parent) {
        bool exists = false;
        for (const domain::FileEntry &entry : m_entries) {
            if (entry.name == name) {
                exists = true;
                break;
            }
        }
        if (exists) {
            setSelectedNames(QStringList{name});
            return true;
        }
        // 索引可能略滞后：保留待选中项并刷新一次，加载完成后再选中。
        m_pendingSelection = cleaned;
        reload(true);
        return true;
    }
    openPath(parent);
    if (currentTab().path == parent) {
        m_pendingSelection = cleaned;
        return true;
    }
    return false;
}

} // namespace commands
} // namespace miaolan
