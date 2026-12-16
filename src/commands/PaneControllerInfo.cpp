#include "commands/PaneController.h"

#include "domain/RemoteModels.h"
#include "services/filesystem/ArchiveNavigator.h"

#include <QStorageInfo>

namespace miaolan {
namespace commands {

namespace {

bool localDirectoryForSpace(const QString &path)
{
    return !path.isEmpty() && !domain::isRemoteTabPath(path)
           && !services::ArchiveNavigator::isArchivePath(path);
}

} // namespace

qint64 PaneController::availableBytes() const
{
    const QString path = currentTab().path;
    if (!localDirectoryForSpace(path)) {
        return -1;
    }
    const QStorageInfo storage(path);
    if (!storage.isValid() || !storage.isReady()) {
        return -1;
    }
    return storage.bytesAvailable();
}

qint64 PaneController::totalBytes() const
{
    const QString path = currentTab().path;
    if (!localDirectoryForSpace(path)) {
        return -1;
    }
    const QStorageInfo storage(path);
    if (!storage.isValid() || !storage.isReady()) {
        return -1;
    }
    return storage.bytesTotal();
}

} // namespace commands
} // namespace miaolan
