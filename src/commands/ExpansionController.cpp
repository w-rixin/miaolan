#include "commands/ExpansionController.h"

#include "services/filesystem/DirectoryLoader.h"

namespace miaolan {
namespace commands {

ExpansionController::ExpansionController(services::DirectoryLoader *loader, QObject *parent)
    : QObject(parent),
      m_loader(loader)
{
    if (m_loader) {
        connect(m_loader, &services::DirectoryLoader::loadFinished, this,
                &ExpansionController::onLoadFinished);
    }
}

void ExpansionController::setDirectory(const QString &dir)
{
    if (m_directory == dir) {
        return;
    }
    m_directory = dir;
    m_expanded.clear();
    m_children.clear();
    m_pending.clear();
    m_loading.clear();
}

bool ExpansionController::isExpanded(const QString &absPath) const
{
    return m_expanded.contains(absPath);
}

void ExpansionController::requestChildren(const QString &absPath)
{
    if (!m_loader || absPath.isEmpty() || m_children.contains(absPath)
        || m_loading.contains(absPath)) {
        return;
    }
    const quint64 requestId = services::DirectoryLoader::nextRequestId();
    m_pending.insert(requestId, absPath);
    m_loading.insert(absPath);
    m_loader->requestLoad(requestId, absPath);
}

void ExpansionController::toggle(const QString &absPath)
{
    if (absPath.isEmpty()) {
        return;
    }
    if (m_expanded.contains(absPath)) {
        m_expanded.remove(absPath);
    } else {
        m_expanded.insert(absPath);
        requestChildren(absPath);
    }
    emit expansionChanged();
}

void ExpansionController::collapseAll()
{
    if (m_expanded.isEmpty()) {
        return;
    }
    m_expanded.clear();
    emit expansionChanged();
}

QStringList ExpansionController::relativeExpandedPaths() const
{
    QStringList result;
    if (m_directory.isEmpty()) {
        return result;
    }
    const QString prefix = m_directory.endsWith(QLatin1Char('/'))
                               ? m_directory
                               : m_directory + QLatin1Char('/');
    for (const QString &absPath : m_expanded) {
        if (absPath.startsWith(prefix) && absPath.size() > prefix.size()) {
            result.append(absPath.mid(prefix.size()));
        }
    }
    result.sort();
    return result;
}

void ExpansionController::restoreExpandedPaths(const QStringList &paths)
{
    QSet<QString> restored;
    if (!m_directory.isEmpty()) {
        const QString prefix = m_directory.endsWith(QLatin1Char('/'))
                                   ? m_directory
                                   : m_directory + QLatin1Char('/');
        for (const QString &relative : paths) {
            if (!relative.isEmpty() && !relative.contains(QStringLiteral(".."))) {
                restored.insert(prefix + relative);
            }
        }
    }
    if (restored == m_expanded) {
        return;
    }
    m_expanded = restored;
    for (const QString &absPath : restored) {
        requestChildren(absPath);
    }
    emit expansionChanged();
}

void ExpansionController::onLoadFinished(quint64 requestId, const QString &path,
                                          const QList<domain::FileEntry> &entries,
                                          const QString &error)
{
    Q_UNUSED(path);
    const auto it = m_pending.constFind(requestId);
    if (it == m_pending.constEnd()) {
        return;
    }
    const QString absPath = it.value();
    m_pending.remove(requestId);
    m_loading.remove(absPath);
    m_children.insert(absPath, error.isEmpty() ? entries : QList<domain::FileEntry>());
    emit expansionChanged();
}

} // namespace commands
} // namespace miaolan
