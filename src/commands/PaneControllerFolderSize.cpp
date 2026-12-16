#include "commands/PaneController.h"

#include "domain/RemoteModels.h"
#include "services/filesystem/ArchiveNavigator.h"
#include "services/filesystem/DirectorySizeCounter.h"

#include <QDir>

namespace miaolan {
namespace commands {

void PaneController::requestFolderSizes()
{
    // 仅本地普通目录统计大小；远程/压缩包内不统计。
    if (isRemoteTab()
        || services::ArchiveNavigator::isArchivePath(currentTab().path)) {
        return;
    }
    if (!m_sizeCounter) {
        m_sizeCounter = new services::DirectorySizeCounter(this);
        connect(m_sizeCounter, &services::DirectorySizeCounter::sizeReady, this,
                &PaneController::onFolderSizeReady);
    }
    // 目录切换时清空旧缓存，避免同名文件夹沿用上一目录的结果。
    if (m_folderSizePath != currentTab().path) {
        m_folderSizePath = currentTab().path;
        m_folderSizes.clear();
    }
    m_folderSizeRequests.clear();
    int requested = 0;
    for (const domain::FileEntry &entry : m_entries) {
        if (!entry.isDir || entry.isSymlink) {
            continue;
        }
        if (m_folderSizes.contains(entry.name)) {
            continue; // 已缓存，复用上次结果（刷新时不必重复统计）
        }
        if (requested >= kMaxFolderSizes) {
            break;
        }
        const QString fullPath = QDir(currentTab().path).filePath(entry.name);
        const quint64 requestId = m_sizeCounter->requestSize(fullPath);
        m_folderSizeRequests.insert(requestId, entry.name);
        ++requested;
    }
}

qint64 PaneController::cachedFolderSize(const QString &name) const
{
    return m_folderSizes.value(name, -1);
}

void PaneController::onFolderSizeReady(quint64 requestId, const QString &path, qint64 bytes)
{
    Q_UNUSED(path);
    const auto it = m_folderSizeRequests.constFind(requestId);
    if (it == m_folderSizeRequests.constEnd()) {
        return;
    }
    const QString name = it.value();
    m_folderSizeRequests.remove(requestId);
    m_folderSizes.insert(name, bytes);
    emit folderSizeReady(name, bytes);
}

} // namespace commands
} // namespace miaolan
