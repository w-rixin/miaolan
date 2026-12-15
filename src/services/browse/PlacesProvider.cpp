#include "services/browse/PlacesProvider.h"

#include <QFileInfo>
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

    const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo &volume : volumes) {
        if (!volume.isValid() || !volume.isReady()) {
            continue;
        }
        const QString root = volume.rootPath();
        if (root.isEmpty() || root.startsWith(QStringLiteral("/snap"))
            || root.startsWith(QStringLiteral("/run"))) {
            continue;
        }
        QString name = volume.displayName();
        if (name.isEmpty()) {
            name = root;
        }
        appendUnique(places, QStringLiteral("设备"), name, root,
                     QStringLiteral("drive-harddisk"), false);
    }
    return places;
}

} // namespace services
} // namespace miaolan
