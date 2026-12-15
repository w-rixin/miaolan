#include "services/filesystem/EntryInspector.h"

#include "infra/PathUtils.h"

#include <QFile>

#include <cerrno>
#include <cstring>
#include <grp.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

namespace miaolan {
namespace services {

domain::EntryProperties EntryInspector::inspect(const QString &path)
{
    domain::EntryProperties props;
    const QString cleaned = path::clean(path);
    props.path = cleaned;
    props.name = path::displayName(cleaned);

    const QByteArray encoded = QFile::encodeName(cleaned);
    struct stat status {};
    if (::lstat(encoded.constData(), &status) != 0) {
        props.error = QStringLiteral("无法读取属性：%1")
                          .arg(QString::fromLocal8Bit(std::strerror(errno)));
        return props;
    }
    props.exists = true;
    props.isDir = S_ISDIR(status.st_mode);
    props.isSymlink = S_ISLNK(status.st_mode);
    props.size = static_cast<qint64>(status.st_size);
    props.modifiedSecs = static_cast<qint64>(status.st_mtime);
    props.mode = static_cast<quint32>(status.st_mode);

    if (const struct passwd *user = ::getpwuid(status.st_uid)) {
        props.owner = QString::fromLocal8Bit(user->pw_name);
    } else {
        props.owner = QString::number(status.st_uid);
    }
    if (const struct group *grp = ::getgrgid(status.st_gid)) {
        props.group = QString::fromLocal8Bit(grp->gr_name);
    } else {
        props.group = QString::number(status.st_gid);
    }
    if (props.isSymlink) {
        QByteArray buffer(static_cast<size_t>(status.st_size) + 256, '\0');
        const ssize_t length =
            ::readlink(encoded.constData(), buffer.data(), static_cast<size_t>(status.st_size));
        if (length > 0) {
            buffer.truncate(static_cast<int>(length));
            props.linkTarget = QString::fromLocal8Bit(buffer);
        }
    }
    return props;
}

} // namespace services
} // namespace miaolan
