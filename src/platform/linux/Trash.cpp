#include "platform/linux/Trash.h"

#include "infra/PathUtils.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

namespace miaolan {
namespace platform {
namespace {

QString dataHome()
{
    const QByteArray env = qgetenv("XDG_DATA_HOME");
    if (!env.isEmpty()) {
        return QString::fromLocal8Bit(env);
    }
    return QDir::homePath() + QStringLiteral("/.local/share");
}

bool pathExists(const QString &path)
{
    struct stat status {};
    return ::lstat(QFile::encodeName(path).constData(), &status) == 0;
}

bool copyRecursive(const QString &source, const QString &target, QString *error)
{
    struct stat status {};
    if (::lstat(QFile::encodeName(source).constData(), &status) != 0) {
        *error = QStringLiteral("无法读取 %1：%2")
                     .arg(source, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }
    if (S_ISLNK(status.st_mode)) {
        QByteArray link(static_cast<int>(status.st_size) + 1, '\0');
        const ssize_t length =
            ::readlink(QFile::encodeName(source).constData(), link.data(), link.size() - 1);
        if (length < 0) {
            *error = QStringLiteral("无法读取符号链接：%1").arg(source);
            return false;
        }
        link.truncate(static_cast<int>(length));
        if (::symlink(link.constData(), QFile::encodeName(target).constData()) != 0) {
            *error = QStringLiteral("无法创建符号链接：%1").arg(target);
            return false;
        }
        return true;
    }
    if (S_ISDIR(status.st_mode)) {
        if (!QDir().mkpath(target)) {
            *error = QStringLiteral("无法创建目录：%1").arg(target);
            return false;
        }
        const QDir dir(source);
        const QStringList names =
            dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden
                              | QDir::System);
        for (const QString &name : names) {
            if (!copyRecursive(source + QLatin1Char('/') + name,
                               target + QLatin1Char('/') + name, error)) {
                return false;
            }
        }
        ::chmod(QFile::encodeName(target).constData(), status.st_mode & 07777);
        return true;
    }
    if (!QFile::copy(source, target)) {
        *error = QStringLiteral("无法复制 %1 到 %2").arg(source, target);
        return false;
    }
    ::chmod(QFile::encodeName(target).constData(), status.st_mode & 07777);
    return true;
}

bool removeRecursive(const QString &path)
{
    struct stat status {};
    if (::lstat(QFile::encodeName(path).constData(), &status) != 0) {
        return errno == ENOENT;
    }
    if (S_ISDIR(status.st_mode)) {
        const QDir dir(path);
        const QStringList names =
            dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden
                              | QDir::System);
        for (const QString &name : names) {
            if (!removeRecursive(path + QLatin1Char('/') + name)) {
                return false;
            }
        }
        return ::rmdir(QFile::encodeName(path).constData()) == 0;
    }
    return ::unlink(QFile::encodeName(path).constData()) == 0;
}

bool movePath(const QString &source, const QString &target, QString *error)
{
    if (::rename(QFile::encodeName(source).constData(), QFile::encodeName(target).constData())
        == 0) {
        return true;
    }
    if (errno != EXDEV) {
        *error = QStringLiteral("无法移动 %1：%2")
                     .arg(source, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }
    // 跨文件系统：复制后删除源（仅用于回收站移动/还原）。
    if (!copyRecursive(source, target, error)) {
        removeRecursive(target);
        return false;
    }
    if (!removeRecursive(source)) {
        *error = QStringLiteral("已复制到 %1，但无法删除原项目 %2").arg(target, source);
        return false;
    }
    return true;
}

QString uniqueName(const QString &base)
{
    QString candidate = base;
    for (int index = 2; index < 100000; ++index) {
        if (!pathExists(Trash::filesDir() + QLatin1Char('/') + candidate)
            && !pathExists(Trash::infoDir() + QLatin1Char('/') + candidate
                           + QStringLiteral(".trashinfo"))) {
            return candidate;
        }
        candidate = QStringLiteral("%1.%2").arg(base).arg(index);
    }
    return QString();
}

} // namespace

QString Trash::filesDir()
{
    return dataHome() + QStringLiteral("/Trash/files");
}

QString Trash::infoDir()
{
    return dataHome() + QStringLiteral("/Trash/info");
}

TrashResult Trash::moveToTrash(const QString &path)
{
    TrashResult result;
    const QString cleanedPath = path::clean(path);
    if (cleanedPath.isEmpty() || cleanedPath == QStringLiteral("/")) {
        result.error = QStringLiteral("不能删除该路径");
        return result;
    }
    if (!pathExists(cleanedPath)) {
        result.error = QStringLiteral("项目不存在：%1").arg(cleanedPath);
        return result;
    }
    if (!QDir().mkpath(filesDir()) || !QDir().mkpath(infoDir())) {
        result.error = QStringLiteral("无法创建回收站目录");
        return result;
    }
    const QString candidate = uniqueName(path::displayName(cleanedPath));
    if (candidate.isEmpty()) {
        result.error = QStringLiteral("无法在回收站中分配名称");
        return result;
    }
    const QString trashedPath = filesDir() + QLatin1Char('/') + candidate;
    QString moveError;
    if (!movePath(cleanedPath, trashedPath, &moveError)) {
        result.error = moveError;
        return result;
    }

    const QString infoPath = infoDir() + QLatin1Char('/') + candidate
                             + QStringLiteral(".trashinfo");
    QSaveFile infoFile(infoPath);
    if (!infoFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        // 信息写入失败：把项目移回原位置，避免出现无法还原的回收站项目。
        QString restoreError;
        movePath(trashedPath, cleanedPath, &restoreError);
        result.error = QStringLiteral("无法写入回收站信息文件");
        return result;
    }
    const QByteArray encodedPath =
        QUrl::toPercentEncoding(cleanedPath, QByteArray("/"));
    const QByteArray content =
        QByteArray("[Trash Info]\nPath=") + encodedPath + QByteArray("\nDeletionDate=")
        + QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"))
              .toLatin1()
        + QByteArray("\n");
    infoFile.write(content);
    if (!infoFile.commit()) {
        QString restoreError;
        movePath(trashedPath, cleanedPath, &restoreError);
        result.error = QStringLiteral("无法写入回收站信息文件");
        return result;
    }
    result.ok = true;
    result.trashedPath = trashedPath;
    result.infoPath = infoPath;
    return result;
}

bool Trash::restore(const QString &infoPath, QString *restoredPath, QString *error)
{
    QFile infoFile(infoPath);
    if (!infoFile.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("无法读取回收站信息：%1").arg(infoPath);
        return false;
    }
    QString encodedOriginal;
    const QList<QByteArray> lines = infoFile.readAll().split('\n');
    for (const QByteArray &rawLine : lines) {
        const QByteArray line = rawLine.trimmed();
        if (line.startsWith("Path=")) {
            encodedOriginal = QString::fromLatin1(line.mid(5));
            break;
        }
    }
    if (encodedOriginal.isEmpty()) {
        *error = QStringLiteral("回收站信息缺少原路径");
        return false;
    }
    const QString originalPath =
        QUrl::fromPercentEncoding(encodedOriginal.toUtf8());
    const QString infoName = QFileInfo(infoPath).fileName();
    const QString candidate = infoName.left(infoName.size()
                                             - static_cast<int>(qstrlen(".trashinfo")));
    const QString trashedPath = filesDir() + QLatin1Char('/') + candidate;
    if (!pathExists(trashedPath)) {
        *error = QStringLiteral("回收站中的项目已不存在：%1").arg(candidate);
        return false;
    }
    if (pathExists(originalPath)) {
        *error = QStringLiteral("原位置已存在同名项目：%1").arg(originalPath);
        return false;
    }
    const QString parentDir = originalPath.left(originalPath.lastIndexOf(QLatin1Char('/')));
    if (!parentDir.isEmpty() && !QDir().mkpath(parentDir)) {
        *error = QStringLiteral("无法恢复目录：%1").arg(parentDir);
        return false;
    }
    QString moveError;
    if (!movePath(trashedPath, originalPath, &moveError)) {
        *error = moveError;
        return false;
    }
    QFile::remove(infoPath);
    if (restoredPath) {
        *restoredPath = originalPath;
    }
    return true;
}

// 解析单个 .trashinfo：读取 Path/DeletionDate，并推导 files 中的实体名。
TrashItem parseInfo(const QString &infoPath)
{
    TrashItem item;
    item.infoPath = infoPath;
    const QString infoName = QFileInfo(infoPath).fileName();
    item.name = infoName.left(infoName.size() - static_cast<int>(qstrlen(".trashinfo")));

    QFile infoFile(infoPath);
    if (!infoFile.open(QIODevice::ReadOnly)) {
        return item;
    }
    const QList<QByteArray> lines = infoFile.readAll().split('\n');
    for (const QByteArray &rawLine : lines) {
        const QByteArray line = rawLine.trimmed();
        if (line.startsWith("Path=")) {
            item.originalPath =
                QUrl::fromPercentEncoding(QByteArray(line.mid(5)).trimmed());
        } else if (line.startsWith("DeletionDate=")) {
            item.deletionDate = QString::fromLatin1(line.mid(13).trimmed());
        }
    }
    return item;
}

QVector<TrashItem> Trash::listItems()
{
    QVector<TrashItem> items;
    const QDir infoDirObject(infoDir());
    if (!infoDirObject.exists()) {
        return items;
    }
    const QStringList infoFiles =
        infoDirObject.entryList(QStringList() << QStringLiteral("*.trashinfo"),
                                QDir::Files | QDir::NoSymLinks, QDir::Name);
    for (const QString &fileName : infoFiles) {
        const TrashItem item = parseInfo(infoDir() + QLatin1Char('/') + fileName);
        if (!item.originalPath.isEmpty()) {
            items.append(item);
        }
    }
    // 按删除时间倒序（字符串 ISO 格式可直接比较）。
    std::sort(items.begin(), items.end(), [](const TrashItem &a, const TrashItem &b) {
        return a.deletionDate > b.deletionDate;
    });
    return items;
}

bool Trash::permanentDelete(const QString &infoPath, QString *error)
{
    const QString infoName = QFileInfo(infoPath).fileName();
    const QString candidate = infoName.left(infoName.size()
                                             - static_cast<int>(qstrlen(".trashinfo")));
    const QString trashedPath = filesDir() + QLatin1Char('/') + candidate;
    if (pathExists(trashedPath) && !removeRecursive(trashedPath)) {
        if (error) {
            *error = QStringLiteral("无法永久删除项目：%1").arg(candidate);
        }
        return false;
    }
    if (!QFile::remove(infoPath)) {
        if (error) {
            *error = QStringLiteral("无法删除回收站信息：%1").arg(infoName);
        }
        return false;
    }
    return true;
}

int Trash::empty(QString *error)
{
    const QVector<TrashItem> items = listItems();
    int removed = 0;
    for (const TrashItem &item : items) {
        QString itemError;
        if (permanentDelete(item.infoPath, &itemError)) {
            ++removed;
        } else if (error && itemError.isEmpty()) {
            *error = itemError;
        }
    }
    return removed;
}

} // namespace platform
} // namespace miaolan
