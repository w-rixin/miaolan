#include "services/filesystem/ArchiveEditor.h"

#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveReader.h"
#include "services/filesystem/ArchiveWriter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QStringList>

namespace miaolan {
namespace services {
namespace {

const QString kInnerSep = QStringLiteral("/");

bool isSafeName(const QString &name)
{
    if (name.isEmpty() || name == QStringLiteral(".") || name == QStringLiteral("..")) {
        return false;
    }
    return !name.contains(QLatin1Char('/')) && !name.contains(QLatin1Char('\\'));
}

// 校验并组装包内相对路径，拒绝绝对路径与 ".." 逃逸段。
bool joinInner(const QString &base, const QString &name, QString *out)
{
    const QString combined = base.isEmpty() ? name : base + kInnerSep + name;
    const QStringList parts = combined.split(QLatin1Char('/'), QString::SkipEmptyParts);
    QStringList kept;
    for (const QString &part : parts) {
        if (part == QStringLiteral(".") || part.isEmpty()) {
            continue;
        }
        if (part == QStringLiteral("..")) {
            if (kept.isEmpty()) {
                return false;
            }
            kept.removeLast();
            continue;
        }
        kept.append(part);
    }
    if (kept.isEmpty()) {
        return false;
    }
    *out = kept.join(kInnerSep);
    return true;
}

QString stagePath(const QString &staging, const QString &inner)
{
    return inner.isEmpty() ? staging : staging + kInnerSep + inner;
}

bool copyTree(const QString &source, const QString &target, QString *error)
{
    const QFileInfo info(source);
    if (!info.exists()) {
        if (error) {
            *error = QStringLiteral("源项目不存在：%1").arg(source);
        }
        return false;
    }
    if (info.isDir()) {
        if (!QDir().mkpath(target)) {
            if (error) {
                *error = QStringLiteral("无法创建目录：%1").arg(target);
            }
            return false;
        }
        const QFileInfoList children =
            QDir(source).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden
                                           | QDir::System,
                                       QDir::Name);
        for (const QFileInfo &child : children) {
            if (!copyTree(child.absoluteFilePath(), path::child(target, child.fileName()), error)) {
                return false;
            }
        }
        return true;
    }
    const QFileInfo targetInfo(target);
    if (!QDir().mkpath(targetInfo.absolutePath())) {
        if (error) {
            *error = QStringLiteral("无法创建目录：%1").arg(targetInfo.absolutePath());
        }
        return false;
    }
    if (QFile::exists(target) && !QFile::remove(target)) {
        if (error) {
            *error = QStringLiteral("无法覆盖文件：%1").arg(target);
        }
        return false;
    }
    if (!QFile::copy(source, target)) {
        if (error) {
            *error = QStringLiteral("无法复制文件：%1").arg(source);
        }
        return false;
    }
    return true;
}

bool applyOne(const domain::ArchiveEditAction &action, const QString &staging, QString *error)
{
    switch (action.kind) {
    case domain::ArchiveEditKind::CreateFolder: {
        if (!isSafeName(action.name)) {
            if (error) {
                *error = QStringLiteral("文件夹名称无效：%1").arg(action.name);
            }
            return false;
        }
        QString inner;
        if (!joinInner(action.path, action.name, &inner)) {
            if (error) {
                *error = QStringLiteral("无效的文件夹路径");
            }
            return false;
        }
        const QString target = stagePath(staging, inner);
        if (QFileInfo(target).exists()) {
            if (error) {
                *error = QStringLiteral("包内已存在同名项目：%1").arg(action.name);
            }
            return false;
        }
        return QDir().mkpath(target);
    }
    case domain::ArchiveEditKind::CreateFile: {
        if (!isSafeName(action.name)) {
            if (error) {
                *error = QStringLiteral("文件名称无效：%1").arg(action.name);
            }
            return false;
        }
        QString inner;
        if (!joinInner(action.path, action.name, &inner)) {
            if (error) {
                *error = QStringLiteral("无效的文件路径");
            }
            return false;
        }
        const QString target = stagePath(staging, inner);
        if (QFileInfo(target).exists()) {
            if (error) {
                *error = QStringLiteral("包内已存在同名项目：%1").arg(action.name);
            }
            return false;
        }
        if (!QDir().mkpath(QFileInfo(target).absolutePath())) {
            if (error) {
                *error = QStringLiteral("无法创建目录");
            }
            return false;
        }
        QFile file(target);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            if (error) {
                *error = QStringLiteral("无法创建文件：%1").arg(action.name);
            }
            return false;
        }
        if (!action.content.isEmpty() && file.write(action.content) != action.content.size()) {
            if (error) {
                *error = QStringLiteral("写入文件失败：%1").arg(action.name);
            }
            return false;
        }
        return true;
    }
    case domain::ArchiveEditKind::Rename: {
        if (!isSafeName(action.name)) {
            if (error) {
                *error = QStringLiteral("新名称无效：%1").arg(action.name);
            }
            return false;
        }
        QString sourceInner;
        if (!joinInner(QString(), action.path, &sourceInner)) {
            if (error) {
                *error = QStringLiteral("无效的源路径");
            }
            return false;
        }
        const int slash = sourceInner.lastIndexOf(QLatin1Char('/'));
        const QString parent = slash < 0 ? QString() : sourceInner.left(slash);
        QString targetInner;
        if (!joinInner(parent, action.name, &targetInner)) {
            if (error) {
                *error = QStringLiteral("无效的目标路径");
            }
            return false;
        }
        const QString source = stagePath(staging, sourceInner);
        const QString target = stagePath(staging, targetInner);
        if (!QFileInfo::exists(source)) {
            if (error) {
                *error = QStringLiteral("包内找不到项目：%1").arg(action.path);
            }
            return false;
        }
        if (QFileInfo::exists(target)) {
            if (error) {
                *error = QStringLiteral("包内已存在同名项目：%1").arg(action.name);
            }
            return false;
        }
        if (QFileInfo(source).isDir()) {
            return QDir().rename(source, target);
        }
        return QFile::rename(source, target);
    }
    case domain::ArchiveEditKind::Remove: {
        QString inner;
        if (!joinInner(QString(), action.path, &inner)) {
            if (error) {
                *error = QStringLiteral("无效的删除路径");
            }
            return false;
        }
        const QString target = stagePath(staging, inner);
        const QFileInfo info(target);
        if (!info.exists()) {
            return true; // 幂等：已不存在视为成功
        }
        if (info.isDir()) {
            return QDir(target).removeRecursively();
        }
        return QFile::remove(target);
    }
    case domain::ArchiveEditKind::Import: {
        const QString sourceName = path::displayName(path::clean(action.source));
        if (!isSafeName(sourceName)) {
            if (error) {
                *error = QStringLiteral("导入项目的名称无效");
            }
            return false;
        }
        QString inner;
        if (!joinInner(action.path, sourceName, &inner)) {
            if (error) {
                *error = QStringLiteral("无效的导入路径");
            }
            return false;
        }
        const QString target = stagePath(staging, inner);
        if (QFileInfo::exists(target)) {
            if (error) {
                *error = QStringLiteral("包内已存在同名项目：%1").arg(sourceName);
            }
            return false;
        }
        return copyTree(action.source, target, error);
    }
    }
    return true;
}

QString tempArchivePath(const QString &archiveFile, const QString &tag)
{
    const QFileInfo info(archiveFile);
    return QStringLiteral("%1/%2.miaolan-%3-%4")
        .arg(info.absolutePath(), info.fileName(), tag,
             QString::number(QCoreApplication::applicationPid()));
}

} // namespace

bool ArchiveEditor::writableFormat(const QString &archiveFile, QString *format, QString *error)
{
    const QString lower = QFileInfo(archiveFile).fileName().toLower();
    QString detected;
    if (lower.endsWith(QStringLiteral(".zip"))) {
        detected = QStringLiteral("zip");
    } else if (lower.endsWith(QStringLiteral(".7z"))) {
        detected = QStringLiteral("7z");
    } else if (lower.endsWith(QStringLiteral(".tar.gz")) || lower.endsWith(QStringLiteral(".tgz"))) {
        detected = QStringLiteral("tar.gz");
    } else if (lower.endsWith(QStringLiteral(".tar"))) {
        detected = QStringLiteral("tar");
    }
    if (detected.isEmpty()) {
        if (error) {
            *error = QStringLiteral("该格式暂不支持原地编辑，请解压后重新压缩（支持 zip / 7z / tar.gz / tar）");
        }
        return false;
    }
    if (format) {
        *format = detected;
    }
    return true;
}

bool ArchiveEditor::edit(const domain::ArchiveEditPlan &plan,
                         const std::function<void(qint64, qint64, const QString &)> &progress,
                         const std::function<bool()> &cancelled, QString *error)
{
    const QString archiveFile = path::clean(plan.archiveFile);
    if (archiveFile.isEmpty() || !QFileInfo::exists(archiveFile)) {
        if (error) {
            *error = QStringLiteral("压缩包不存在");
        }
        return false;
    }
    QString format;
    if (!writableFormat(archiveFile, &format, error)) {
        return false;
    }
    if (cancelled && cancelled()) {
        if (error) {
            *error = QStringLiteral("已取消");
        }
        return false;
    }

    QTemporaryDir tempDir;
    if (!tempDir.isValid()) {
        if (error) {
            *error = QStringLiteral("无法创建临时目录");
        }
        return false;
    }
    const QString staging = path::child(tempDir.path(), QStringLiteral("stage"));
    QString extractError;
    if (!ArchiveReader::extractAll(archiveFile, staging, cancelled, progress, &extractError)) {
        if (error) {
            *error = cancelled && cancelled() ? QStringLiteral("已取消") : extractError;
        }
        return false;
    }

    for (const domain::ArchiveEditAction &action : plan.actions) {
        if (cancelled && cancelled()) {
            if (error) {
                *error = QStringLiteral("已取消");
            }
            return false;
        }
        if (!applyOne(action, staging, error)) {
            return false;
        }
    }

    QStringList sources;
    const QFileInfoList top =
        QDir(staging).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden
                                        | QDir::System,
                                    QDir::Name);
    for (const QFileInfo &entry : top) {
        sources.append(entry.absoluteFilePath());
    }
    if (sources.isEmpty()) {
        if (error) {
            *error = QStringLiteral("压缩包内没有任何内容，已取消保存");
        }
        return false;
    }

    const QString newArchive = tempArchivePath(archiveFile, QStringLiteral("new"));
    const QString backup = tempArchivePath(archiveFile, QStringLiteral("bak"));
    QFile::remove(newArchive);
    QFile::remove(backup);
    QString packError;
    if (!ArchiveWriter::compress(sources, newArchive, format, progress, cancelled, &packError)) {
        QFile::remove(newArchive);
        if (error) {
            *error = cancelled && cancelled() ? QStringLiteral("已取消") : packError;
        }
        return false;
    }
    if (!QFile::rename(archiveFile, backup)) {
        QFile::remove(newArchive);
        if (error) {
            *error = QStringLiteral("无法备份原压缩包");
        }
        return false;
    }
    if (!QFile::rename(newArchive, archiveFile)) {
        QFile::rename(backup, archiveFile); // 回滚
        QFile::remove(newArchive);
        if (error) {
            *error = QStringLiteral("写回压缩包失败，已还原原文件");
        }
        return false;
    }
    QFile::remove(backup);
    return true;
}

} // namespace services
} // namespace miaolan
