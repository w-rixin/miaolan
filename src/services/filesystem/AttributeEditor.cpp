#include "services/filesystem/AttributeEditor.h"

#include <QByteArray>
#include <QFile>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

namespace miaolan {
namespace services {
namespace {

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

QString errnoText()
{
    return QString::fromLocal8Bit(std::strerror(errno));
}

bool resolveUser(const QString &name, uid_t *uid, QString *error)
{
    bool numeric = false;
    const uint value = name.toUInt(&numeric);
    if (numeric) {
        *uid = static_cast<uid_t>(value);
        return true;
    }
    const struct passwd *entry = ::getpwnam(name.toUtf8().constData());
    if (!entry) {
        return fail(error, QStringLiteral("未知的所有者：%1").arg(name));
    }
    *uid = entry->pw_uid;
    return true;
}

bool resolveGroup(const QString &name, gid_t *gid, QString *error)
{
    bool numeric = false;
    const uint value = name.toUInt(&numeric);
    if (numeric) {
        *gid = static_cast<gid_t>(value);
        return true;
    }
    const struct group *entry = ::getgrnam(name.toUtf8().constData());
    if (!entry) {
        return fail(error, QStringLiteral("未知的属组：%1").arg(name));
    }
    *gid = entry->gr_gid;
    return true;
}

bool applyOne(const QString &path, const domain::AttributeChanges &changes, QString *error)
{
    const QByteArray encoded = QFile::encodeName(path);
    struct stat status {};
    if (::lstat(encoded.constData(), &status) != 0) {
        return fail(error, QStringLiteral("无法读取属性：%1").arg(errnoText()));
    }
    if (S_ISLNK(status.st_mode)) {
        return fail(error, QStringLiteral("符号链接不支持修改属性"));
    }
    if (changes.changeMode) {
        if (::chmod(encoded.constData(), static_cast<mode_t>(changes.mode)) != 0) {
            return fail(error, QStringLiteral("修改权限失败：%1").arg(errnoText()));
        }
    }
    if (changes.changeOwner || changes.changeGroup) {
        uid_t uid = status.st_uid;
        gid_t gid = status.st_gid;
        if (changes.changeOwner && !resolveUser(changes.owner, &uid, error)) {
            return false;
        }
        if (changes.changeGroup && !resolveGroup(changes.group, &gid, error)) {
            return false;
        }
        if ((uid != status.st_uid || gid != status.st_gid)
            && ::chown(encoded.constData(), uid, gid) != 0) {
            return fail(error, QStringLiteral("修改所有者失败：%1").arg(errnoText()));
        }
    }
    if (changes.changeModified) {
        struct timespec times[2];
        times[0] = status.st_atim;
        times[1].tv_sec = static_cast<time_t>(changes.modifiedSecs);
        times[1].tv_nsec = 0;
        if (::utimensat(AT_FDCWD, encoded.constData(), times, AT_SYMLINK_NOFOLLOW) != 0) {
            return fail(error, QStringLiteral("修改时间失败：%1").arg(errnoText()));
        }
    }
    return true;
}

} // namespace

bool AttributeEditor::apply(const QStringList &paths, const domain::AttributeChanges &raw,
                            int *succeeded, int *failed, QString *firstError, QString *error)
{
    if (succeeded) {
        *succeeded = 0;
    }
    if (failed) {
        *failed = 0;
    }
    if (firstError) {
        firstError->clear();
    }
    if (error) {
        error->clear();
    }
    if (paths.isEmpty()) {
        return fail(error, QStringLiteral("未选择要修改属性的项目"));
    }
    domain::AttributeChanges changes;
    if (!domain::normalizeAttributeChanges(raw, &changes, error)) {
        return false;
    }
    // 先解析所有者/属组，名称无效时整体拒绝，避免只改到一半。
    uid_t probeUid = 0;
    gid_t probeGid = 0;
    if (changes.changeOwner && !resolveUser(changes.owner, &probeUid, error)) {
        return false;
    }
    if (changes.changeGroup && !resolveGroup(changes.group, &probeGid, error)) {
        return false;
    }
    int okCount = 0;
    int failCount = 0;
    QString first;
    for (const QString &path : paths) {
        QString itemError;
        if (applyOne(path, changes, &itemError)) {
            ++okCount;
        } else {
            ++failCount;
            if (first.isEmpty()) {
                first = QStringLiteral("%1：%2").arg(path, itemError);
            }
        }
    }
    if (succeeded) {
        *succeeded = okCount;
    }
    if (failed) {
        *failed = failCount;
    }
    if (firstError) {
        *firstError = first;
    }
    return true;
}

} // namespace services
} // namespace miaolan
