#include "services/filesystem/DirectoryLoader.h"

#include "infra/Runnable.h"
#include "services/filesystem/ArchiveNavigator.h"

#include <QFile>
#include <QMetaObject>
#include <QThreadPool>

#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace miaolan {
namespace services {
namespace {

struct LoadResult {
    quint64 requestId = 0;
    QString path;
    QList<domain::FileEntry> entries;
    QString error;
};

// 探测子目录是否为空（只读打开，忽略 . 与 ..）；最多探测前 kMaxDirProbes 个目录，避免大目录额外开销过大。
constexpr int kMaxDirProbes = 2000;

bool directoryIsEmpty(int parentFd, const char *name)
{
    if (parentFd < 0) {
        return false;
    }
    const int subFd = ::openat(parentFd, name, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (subFd < 0) {
        return false;
    }
    DIR *sub = ::fdopendir(subFd);
    if (!sub) {
        ::close(subFd);
        return false;
    }
    bool empty = true;
    struct dirent *child = nullptr;
    while ((child = ::readdir(sub)) != nullptr) {
        if (std::strcmp(child->d_name, ".") != 0 && std::strcmp(child->d_name, "..") != 0) {
            empty = false;
            break;
        }
    }
    ::closedir(sub);
    return empty;
}

void enumerateDirectory(const QString &path, LoadResult &result)
{
    const QByteArray encoded = QFile::encodeName(path);
    DIR *directory = ::opendir(encoded.constData());
    if (!directory && errno == ENOENT) {
        // 非 UTF-8 locale 下，中文挂载点路径按本地编码可能打不开，回退 UTF-8 再试。
        const QByteArray utf8 = path.toUtf8();
        if (utf8 != encoded) {
            directory = ::opendir(utf8.constData());
        }
    }
    if (!directory) {
        const int savedErrno = errno;
        if (savedErrno == EACCES) {
            result.error = QStringLiteral("无法打开目录：权限不足");
        } else if (savedErrno == ENOENT) {
            result.error = QStringLiteral("目录不存在");
        } else {
            result.error = QStringLiteral("无法打开目录：%1")
                               .arg(QString::fromLocal8Bit(std::strerror(savedErrno)));
        }
        return;
    }

    const int directoryFd = ::dirfd(directory);
    result.entries.reserve(256);
    int dirProbes = 0;
    struct dirent *item = nullptr;
    while ((item = ::readdir(directory)) != nullptr) {
        const char *rawName = item->d_name;
        if (std::strcmp(rawName, ".") == 0 || std::strcmp(rawName, "..") == 0) {
            continue;
        }

        struct stat status {};
        if (directoryFd < 0
            || ::fstatat(directoryFd, rawName, &status, AT_SYMLINK_NOFOLLOW) != 0) {
            continue; // 枚举期间被删除/无权限的条目直接跳过
        }

        domain::FileEntry entry;
        entry.name = QString::fromLocal8Bit(rawName);
        entry.isDir = S_ISDIR(status.st_mode);
        entry.isSymlink = S_ISLNK(status.st_mode);
        entry.isHidden = entry.name.startsWith(QLatin1Char('.'));
        entry.size = S_ISREG(status.st_mode) ? static_cast<qint64>(status.st_size) : 0;
        entry.modifiedSecs = static_cast<qint64>(status.st_mtime);
        if (entry.isDir && !entry.isSymlink && dirProbes < kMaxDirProbes) {
            ++dirProbes;
            entry.isEmptyDir = directoryIsEmpty(directoryFd, rawName);
        }
        result.entries.append(entry);
    }
    ::closedir(directory);
}

} // namespace

DirectoryLoader::DirectoryLoader(QObject *parent)
    : QObject(parent), m_alive(std::make_shared<std::atomic_bool>(true))
{
}

DirectoryLoader::~DirectoryLoader()
{
    m_alive->store(false);
}

quint64 DirectoryLoader::nextRequestId()
{
    static std::atomic<quint64> counter{0};
    return ++counter;
}

void DirectoryLoader::requestLoad(quint64 requestId, const QString &path)
{
    auto result = std::make_shared<LoadResult>();
    result->requestId = requestId;
    result->path = path;

    DirectoryLoader *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    infra::runInPool([self, alive, result]() {
        if (ArchiveNavigator::isArchivePath(result->path)) {
            ArchiveNavigator::listDirectory(result->path, &result->entries, &result->error);
        } else {
            enumerateDirectory(result->path, *result);
        }
        if (!alive->load()) {
            return;
        }
        QMetaObject::invokeMethod(
            self,
            [self, result]() {
                self->loadFinished(result->requestId, result->path, result->entries,
                                   result->error);
            },
            Qt::QueuedConnection);
    });
}

} // namespace services
} // namespace miaolan
