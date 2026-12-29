#include "services/browse/PlacesProvider.h"

#include "services/browse/MountScanner.h"

#include <QFileInfo>
#include <QStandardPaths>

namespace miaolan {
namespace services {
namespace {

struct CommonDirectory {
    const char *name;
    QStandardPaths::StandardLocation location;
    const char *icon;
};

void appendUnique(QList<domain::Place> &places, const QString &section, const QString &name,
                  const QString &path, const QString &iconName, bool favorite)
{
    for (const domain::Place &place : places) {
        if (place.section == section && place.path == path) {
            return;
        }
    }
    domain::Place place;
    place.section = section;
    place.name = name;
    place.path = path;
    place.iconName = iconName;
    place.isFavorite = favorite;
    places.append(place);
}

QString friendlyNetworkName(const MountEntry &entry)
{
    QString source = entry.device;
    if (source.isEmpty() || source.startsWith(QStringLiteral("/dev/"))) {
        source = QFileInfo(entry.root).fileName();
    }
    while (source.startsWith(QStringLiteral("//"))) {
        source.remove(0, 1);
    }
    for (const char *scheme : {"smb:", "ftp:", "sftp:", "dav:", "davs:", "http:", "https:",
                               "ssh:", "afp:", "nfs:", "cifs"}) {
        if (source.startsWith(QString::fromLatin1(scheme), Qt::CaseInsensitive)) {
            source.remove(0, QString::fromLatin1(scheme).size());
            break;
        }
    }
    while (source.startsWith(QLatin1Char('/'))) {
        source.remove(0, 1);
    }
    if (source.isEmpty()) {
        source = QFileInfo(entry.root).fileName();
    }
    if (source.isEmpty()) {
        source = QStringLiteral("网络共享");
    }
    return source;
}

} // namespace

QList<domain::Place> PlacesProvider::build(const Favorites &favorites)
{
    QList<domain::Place> places;

    for (const FavoriteItem &item : favorites.items()) {
        appendUnique(places, QStringLiteral("收藏"), item.name, item.path,
                     QStringLiteral("starred"), true);
    }

    const CommonDirectory common[] = {
        {"主目录", QStandardPaths::HomeLocation, "user-home"},
        {"桌面", QStandardPaths::DesktopLocation, "folder"},
        {"文档", QStandardPaths::DocumentsLocation, "folder-documents"},
        {"下载", QStandardPaths::DownloadLocation, "folder-download"},
        {"图片", QStandardPaths::PicturesLocation, "folder-pictures"},
        {"音乐", QStandardPaths::MusicLocation, "folder-music"},
        // Qt 5.12：视频目录的枚举名是 MoviesLocation（VideosLocation 是更高版本才出现的别名）
        {"视频", QStandardPaths::MoviesLocation, "folder-videos"},
    };
    for (const CommonDirectory &entry : common) {
        const QString location =
            QStandardPaths::writableLocation(entry.location);
        if (location.isEmpty() || !QFileInfo(location).isDir()) {
            continue;
        }
        appendUnique(places, QStringLiteral("常用"), QString::fromUtf8(entry.name),
                     location, QString::fromLatin1(entry.icon), false);
    }

    // 设备分组：真实块设备（数据盘、系统盘、光驱），按 mount 源去重避免"假盘"。
    // 光驱若已放入光盘但未挂载，先尝试 udisksctl / gio 自动挂载再扫描。
    QString mountError;
    MountScanner::ensureOpticalMounted(&mountError);
    const QList<MountEntry> mounts = MountScanner::scan();
    QList<QString> dataDisks;
    QList<QString> systemVolumes;
    QList<QString> opticalVolumes;
    for (const MountEntry &entry : mounts) {
        if (entry.optical) {
            opticalVolumes.append(entry.root);
        } else if (entry.network) {
            continue;
        } else if (entry.root == QStringLiteral("/")) {
            systemVolumes.append(entry.root);
        } else {
            dataDisks.append(entry.root);
        }
    }
    for (int index = 0; index < dataDisks.size(); ++index) {
        const QString name = dataDisks.size() == 1
                                 ? QStringLiteral("数据盘")
                                 : QStringLiteral("数据盘 %1").arg(index + 1);
        appendUnique(places, QStringLiteral("设备"), name, dataDisks.at(index),
                     QStringLiteral("drive-harddisk"), false);
    }
    for (const QString &root : systemVolumes) {
        appendUnique(places, QStringLiteral("设备"), QStringLiteral("文件系统"), root,
                     QStringLiteral("drive-harddisk"), false);
    }
    for (int index = 0; index < opticalVolumes.size(); ++index) {
        const QString name = opticalVolumes.size() == 1
                                 ? QStringLiteral("光驱")
                                 : QStringLiteral("光驱 %1").arg(index + 1);
        appendUnique(places, QStringLiteral("设备"), name, opticalVolumes.at(index),
                     QStringLiteral("media-optical"), false);
    }

    // 网络分组：系统已挂载 / gvfs 已连接的网络共享（SMB、NFS、WebDAV、FTP 等）。
    for (const MountEntry &entry : mounts) {
        if (!entry.network) {
            continue;
        }
        appendUnique(places, QStringLiteral("网络"), friendlyNetworkName(entry), entry.root,
                     QStringLiteral("network-server"), false);
    }
    appendUnique(places, QStringLiteral("网络"), QStringLiteral("添加网络位置…"),
                 QStringLiteral("network://add"), QStringLiteral("list-add"), false);
    return places;
}

} // namespace services
} // namespace miaolan
