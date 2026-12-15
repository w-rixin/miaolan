#include "services/operations/FileOps.h"

#include <QByteArray>
#include <QFile>
#include <QString>
#include <QStringList>

#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace miaolan {
namespace services {
namespace fileops {
namespace {

constexpr qint64 kCopyChunk = 4 * 1024 * 1024;
constexpr int kFallbackBuffer = 1024 * 1024;

QString errnoText(int code)
{
    return QString::fromLocal8Bit(std::strerror(code));
}

bool isCancelled(const IOControl &control)
{
    return control.cancelled && control.cancelled();
}

bool interrupted(const IOControl &control)
{
    if (control.waitIfPaused) {
        control.waitIfPaused();
    }
    return isCancelled(control);
}

void reportBytes(const IOControl &control, qint64 bytes)
{
    if (control.onBytes && bytes > 0) {
        control.onBytes(bytes);
    }
}

bool copyRegularFile(const QString &sourcePath, const QString &targetPath,
                     const struct stat &sourceStat, const IOControl &control, QString *error)
{
    const QByteArray encodedSource = QFile::encodeName(sourcePath);
    const int sourceFd = ::open(encodedSource.constData(), O_RDONLY | O_CLOEXEC);
    if (sourceFd < 0) {
        *error = QStringLiteral("无法打开 %1：%2").arg(sourcePath, errnoText(errno));
        return false;
    }

    const QString tempPath =
        targetPath + QStringLiteral(".miaolan-part-") + QString::number(::getpid());
    const QByteArray encodedTemp = QFile::encodeName(tempPath);
    const int targetFd =
        ::open(encodedTemp.constData(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (targetFd < 0) {
        *error = QStringLiteral("无法创建 %1：%2").arg(targetPath, errnoText(errno));
        ::close(sourceFd);
        return false;
    }

    auto fail = [&](const QString &message) {
        ::close(targetFd);
        ::close(sourceFd);
        ::unlink(encodedTemp.constData());
        *error = message;
        return false;
    };

    bool useFallback = false;
    qint64 copied = 0;
    while (true) {
        if (interrupted(control)) {
            return fail(QStringLiteral("已取消"));
        }
        const qint64 n = ::copy_file_range(sourceFd, nullptr, targetFd, nullptr, kCopyChunk, 0);
        if (n > 0) {
            copied += n;
            reportBytes(control, n);
            continue;
        }
        if (n == 0) {
            break;
        }
        const int code = errno;
        if (code == EINTR) {
            continue;
        }
        if (code == ENOSYS || code == EXDEV || code == EOPNOTSUPP || code == EINVAL
            || code == EBADF) {
            useFallback = true;
            break;
        }
        return fail(QStringLiteral("复制 %1 失败：%2").arg(sourcePath, errnoText(code)));
    }

    if (useFallback) {
        if (::lseek(sourceFd, 0, SEEK_SET) < 0 || ::ftruncate(targetFd, 0) != 0
            || ::lseek(targetFd, 0, SEEK_SET) < 0) {
            return fail(QStringLiteral("复制 %1 失败：%2").arg(sourcePath, errnoText(errno)));
        }
        QByteArray buffer;
        buffer.resize(kFallbackBuffer);
        while (true) {
            if (interrupted(control)) {
                return fail(QStringLiteral("已取消"));
            }
            const ssize_t got = ::read(sourceFd, buffer.data(), buffer.size());
            if (got < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return fail(QStringLiteral("读取 %1 失败：%2").arg(sourcePath, errnoText(errno)));
            }
            if (got == 0) {
                break;
            }
            ssize_t written = 0;
            while (written < got) {
                const ssize_t put =
                    ::write(targetFd, buffer.constData() + written, static_cast<size_t>(got - written));
                if (put < 0) {
                    if (errno == EINTR) {
                        continue;
                    }
                    return fail(QStringLiteral("写入 %1 失败：%2")
                                    .arg(targetPath, errnoText(errno)));
                }
                written += put;
            }
            copied += got;
            reportBytes(control, got);
        }
    }
    Q_UNUSED(copied);

    const struct timespec times[2] = {sourceStat.st_atim, sourceStat.st_mtim};
    ::futimens(targetFd, times);
    ::fchmod(targetFd, sourceStat.st_mode & 07777);
    if (::close(targetFd) != 0) {
        ::close(sourceFd);
        ::unlink(encodedTemp.constData());
        *error = QStringLiteral("写入 %1 失败：%2").arg(targetPath, errnoText(errno));
        return false;
    }
    ::close(sourceFd);

    const QByteArray encodedTarget = QFile::encodeName(targetPath);
    if (::rename(encodedTemp.constData(), encodedTarget.constData()) != 0) {
        const int code = errno;
        ::unlink(encodedTemp.constData());
        *error = QStringLiteral("无法写入 %1：%2").arg(targetPath, errnoText(code));
        return false;
    }
    return true;
}

bool copyDirectory(const QString &sourcePath, const QString &targetPath,
                   const struct stat &sourceStat, const IOControl &control, QString *error)
{
    struct stat targetStat {};
    bool created = false;
    if (::lstat(QFile::encodeName(targetPath).constData(), &targetStat) == 0) {
        if (!S_ISDIR(targetStat.st_mode)) {
            *error = QStringLiteral("目标已存在同名非目录项目：%1").arg(targetPath);
            return false;
        }
    } else {
        if (::mkdir(QFile::encodeName(targetPath).constData(), sourceStat.st_mode & 07777) != 0) {
            *error = QStringLiteral("无法创建目录 %1：%2").arg(targetPath, errnoText(errno));
            return false;
        }
        created = true;
    }

    DIR *directory = ::opendir(QFile::encodeName(sourcePath).constData());
    if (!directory) {
        const int code = errno;
        if (created) {
            ::rmdir(QFile::encodeName(targetPath).constData());
        }
        *error = QStringLiteral("无法读取目录 %1：%2").arg(sourcePath, errnoText(code));
        return false;
    }
    QStringList names;
    while (struct dirent *item = ::readdir(directory)) {
        const QByteArray name(item->d_name);
        if (name == "." || name == "..") {
            continue;
        }
        names.append(QString::fromLocal8Bit(name));
    }
    ::closedir(directory);

    for (const QString &name : names) {
        const QString childSource = sourcePath + QLatin1Char('/') + name;
        const QString childTarget = targetPath + QLatin1Char('/') + name;
        if (!copyEntry(childSource, childTarget, control, error)) {
            if (created) {
                QString ignored;
                removeEntry(targetPath, &ignored);
            }
            return false;
        }
    }

    const struct timespec times[2] = {sourceStat.st_atim, sourceStat.st_mtim};
    ::utimensat(AT_FDCWD, QFile::encodeName(targetPath).constData(), times, 0);
    ::chmod(QFile::encodeName(targetPath).constData(), sourceStat.st_mode & 07777);
    return true;
}

} // namespace

bool pathExists(const QString &path)
{
    struct stat status {};
    return ::lstat(QFile::encodeName(path).constData(), &status) == 0;
}

qint64 totalSize(const QString &path)
{
    struct stat status {};
    if (::lstat(QFile::encodeName(path).constData(), &status) != 0) {
        return 0;
    }
    if (S_ISREG(status.st_mode)) {
        return static_cast<qint64>(status.st_size);
    }
    if (!S_ISDIR(status.st_mode)) {
        return 0;
    }
    qint64 sum = 0;
    DIR *directory = ::opendir(QFile::encodeName(path).constData());
    if (!directory) {
        return 0;
    }
    while (struct dirent *item = ::readdir(directory)) {
        const QByteArray name(item->d_name);
        if (name == "." || name == "..") {
            continue;
        }
        sum += totalSize(path + QLatin1Char('/') + QString::fromLocal8Bit(name));
    }
    ::closedir(directory);
    return sum;
}

bool copyEntry(const QString &source, const QString &target, const IOControl &control,
               QString *error)
{
    if (interrupted(control)) {
        *error = QStringLiteral("已取消");
        return false;
    }
    struct stat status {};
    if (::lstat(QFile::encodeName(source).constData(), &status) != 0) {
        *error = QStringLiteral("无法读取 %1：%2").arg(source, errnoText(errno));
        return false;
    }
    if (S_ISLNK(status.st_mode)) {
        QByteArray link(static_cast<size_t>(status.st_size) + 1, '\0');
        const ssize_t length = ::readlink(QFile::encodeName(source).constData(), link.data(),
                                         static_cast<size_t>(status.st_size));
        if (length < 0) {
            *error = QStringLiteral("无法读取符号链接 %1：%2").arg(source, errnoText(errno));
            return false;
        }
        link.truncate(static_cast<int>(length));
        const QByteArray encodedTarget = QFile::encodeName(target);
        ::unlink(encodedTarget.constData());
        if (::symlink(link.constData(), encodedTarget.constData()) != 0) {
            *error = QStringLiteral("无法创建符号链接 %1：%2").arg(target, errnoText(errno));
            return false;
        }
        return true;
    }
    if (S_ISDIR(status.st_mode)) {
        return copyDirectory(source, target, status, control, error);
    }
    if (S_ISREG(status.st_mode)) {
        return copyRegularFile(source, target, status, control, error);
    }
    // 设备/管道等特殊文件跳过（不阻塞、不复制）。
    return true;
}

bool moveEntry(const QString &source, const QString &target, const IOControl &control,
               QString *error)
{
    if (::rename(QFile::encodeName(source).constData(), QFile::encodeName(target).constData())
        == 0) {
        return true;
    }
    if (errno != EXDEV) {
        *error = QStringLiteral("无法移动 %1：%2").arg(source, errnoText(errno));
        return false;
    }
    // 跨设备（如 U 盘）：复制到目标后再删除源。
    if (!copyEntry(source, target, control, error)) {
        QString ignored;
        removeEntry(target, &ignored);
        return false;
    }
    if (!removeEntry(source, error)) {
        return false;
    }
    return true;
}

bool removeEntry(const QString &path, QString *error)
{
    struct stat status {};
    const QByteArray encoded = QFile::encodeName(path);
    if (::lstat(encoded.constData(), &status) != 0) {
        if (errno == ENOENT) {
            return true;
        }
        *error = QStringLiteral("无法删除 %1：%2").arg(path, errnoText(errno));
        return false;
    }
    if (!S_ISDIR(status.st_mode)) {
        if (::unlink(encoded.constData()) != 0 && errno != ENOENT) {
            *error = QStringLiteral("无法删除 %1：%2").arg(path, errnoText(errno));
            return false;
        }
        return true;
    }
    DIR *directory = ::opendir(encoded.constData());
    if (directory) {
        QStringList names;
        while (struct dirent *item = ::readdir(directory)) {
            const QByteArray name(item->d_name);
            if (name == "." || name == "..") {
                continue;
            }
            names.append(QString::fromLocal8Bit(name));
        }
        ::closedir(directory);
        for (const QString &name : names) {
            if (!removeEntry(path + QLatin1Char('/') + name, error)) {
                return false;
            }
        }
    }
    if (::rmdir(encoded.constData()) != 0 && errno != ENOENT) {
        *error = QStringLiteral("无法删除目录 %1：%2").arg(path, errnoText(errno));
        return false;
    }
    return true;
}

} // namespace fileops
} // namespace services
} // namespace miaolan
