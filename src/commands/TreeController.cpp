#include "commands/TreeController.h"

#include "services/filesystem/DirectoryLoader.h"

#include <algorithm>

namespace miaolan {
namespace commands {

TreeController::TreeController(services::DirectoryLoader *loader, QObject *parent)
    : QObject(parent),
      m_loader(loader),
      m_alive(std::make_shared<std::atomic_bool>(true))
{
    if (m_loader) {
        connect(m_loader, &services::DirectoryLoader::loadFinished, this,
                &TreeController::onLoadFinished);
    }
}

TreeController::~TreeController()
{
    m_alive->store(false);
}

void TreeController::requestChildren(const QString &path)
{
    if (!m_loader || path.isEmpty()) {
        emit childrenReady(path, QStringList());
        return;
    }
    const quint64 requestId = services::DirectoryLoader::nextRequestId();
    m_pending.insert(requestId, path);
    m_loader->requestLoad(requestId, path);
}

void TreeController::onLoadFinished(quint64 requestId, const QString &path,
                                    const QList<domain::FileEntry> &entries,
                                    const QString &error)
{
    const auto it = m_pending.find(requestId);
    if (it == m_pending.end()) {
        return;
    }
    m_pending.erase(it);

    QStringList subdirectories;
    if (error.isEmpty()) {
        for (const domain::FileEntry &entry : entries) {
            if (entry.isDir) {
                subdirectories.append(entry.name);
            }
        }
        std::sort(subdirectories.begin(), subdirectories.end(), [](const QString &a, const QString &b) {
            return QString::compare(a, b, Qt::CaseInsensitive) < 0;
        });
    }
    emit childrenReady(path, subdirectories);
}

} // namespace commands
} // namespace miaolan
