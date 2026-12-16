#include "services/browse/PlacesProvider.h"

#include <QFileInfo>
#include <QPair>
#include <QStandardPaths>
#include <QStorageInfo>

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

    // 设备分组只保留用户能理解的类别：数据盘、系统文件系统盘与光驱；
    // 过滤掉 snap/run/boot 与虚拟文件系统挂载，避免侧栏出现大量无意义盘符。
    QList<QPair<QString, QString>> dataDisks;
    QList<QPair<QString, QString>> systemVolumes;
    QList<QPair<QString, QString>> opticalVolumes;
    const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo &volume : volumes) {
        if (!volume.isValid() || !volume.isReady()) {
            continue;
        }
        const QString root = volume.rootPath();
        if (root.isEmpty() || root.startsWith(QStringLiteral("/snap"))
            || root.startsWith(QStringLiteral("/run"))
            || root.startsWith(QStringLiteral("/boot"))) {
            continue;
        }
        const QString fsType = QString::fromLatin1(volume.fileSystemType()).toLower();
        if (fsType == QStringLiteral("squashfs") || fsType == QStringLiteral("overlay")
            || fsType == QStringLiteral("tmpfs") || fsType == QStringLiteral("devtmpfs")
            || fsType == QStringLiteral("proc") || fsType == QStringLiteral("sysfs")
            || fsType == QStringLiteral("efivarfs") || fsType == QStringLiteral("autofs")
            || fsType.startsWith(QStringLiteral("cgroup"))
            || fsType.startsWith(QStringLiteral("fuse"))) {
            continue;
        }
        const QString device = volume.device();
        if (device.startsWith(QStringLiteral("/dev/loop"))) {
            continue;
        }
        const bool optical = device.startsWith(QStringLiteral("/dev/sr"))
                             || fsType == QStringLiteral("iso9660")
                             || fsType == QStringLiteral("udf");
        if (optical) {
            opticalVolumes.append(qMakePair(QStringLiteral("光驱"), root));
        } else if (root == QStringLiteral("/")) {
            systemVolumes.append(qMakePair(QStringLiteral("文件系统"), root));
        } else {
            dataDisks.append(qMakePair(QString(), root));
        }
    }
    for (int index = 0; index < dataDisks.size(); ++index) {
        const QString name = dataDisks.size() == 1
                                 ? QStringLiteral("数据盘")
                                 : QStringLiteral("数据盘 %1").arg(index + 1);
        appendUnique(places, QStringLiteral("设备"), name, dataDisks.at(index).second,
                     QStringLiteral("drive-harddisk"), false);
    }
    for (const auto &item : systemVolumes) {
        appendUnique(places, QStringLiteral("设备"), item.first, item.second,
                     QStringLiteral("drive-harddisk"), false);
    }
    for (const auto &item : opticalVolumes) {
        appendUnique(places, QStringLiteral("设备"), item.first, item.second,
                     QStringLiteral("media-optical"), false);
    }
    return places;
}

} // namespace services
} // namespace miaolan
