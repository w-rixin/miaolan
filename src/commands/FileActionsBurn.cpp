#include "commands/FileActions.h"

#include "infra/PathUtils.h"
#include "platform/linux/DiscBurner.h"

#include <QFileInfo>

namespace miaolan {
namespace commands {

QList<FileActions::BurnDevice> FileActions::burnDevices()
{
    QList<BurnDevice> result;
    const QList<platform::OpticalDrive> drives = platform::DiscBurner::drives();
    for (const platform::OpticalDrive &drive : drives) {
        BurnDevice device;
        device.device = drive.device;
        device.model = drive.model;
        result.append(device);
    }
    return result;
}

QString FileActions::isoBackend()
{
    return platform::DiscBurner::isoBackend();
}

QString FileActions::discBackend()
{
    return platform::DiscBurner::burnBackend();
}

QString FileActions::uniqueIsoPath(const QStringList &paths, const QString &destDir,
                                   const QString &label)
{
    QString base = label.trimmed();
    if (base.isEmpty()) {
        base = paths.size() == 1 ? path::displayName(paths.first()) : QStringLiteral("光盘镜像");
    }
    base.replace(QLatin1Char('/'), QLatin1Char('_'));
    if (base.isEmpty()) {
        base = QStringLiteral("光盘镜像");
    }
    const QString dir = path::clean(destDir);
    QString candidate = path::child(dir, base + QStringLiteral(".iso"));
    for (int index = 2; QFileInfo::exists(candidate) && index < 10000; ++index) {
        candidate = path::child(dir, QStringLiteral("%1 (%2).iso").arg(base).arg(index));
    }
    return candidate;
}

bool FileActions::createIso(const QStringList &paths, const QString &isoPath, const QString &label,
                            QString *output, QString *error)
{
    return platform::DiscBurner::createIso(paths, isoPath, label, output, error);
}

bool FileActions::burnDisc(const QStringList &paths, const QString &device, const QString &label,
                           QString *output, QString *error)
{
    return platform::DiscBurner::burnToDisc(paths, device, label, output, error);
}

} // namespace commands
} // namespace miaolan
