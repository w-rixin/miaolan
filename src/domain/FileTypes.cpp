#include "domain/FileTypes.h"

#include "domain/FileTypeRule.h"

#include <QSet>
#include <QStringList>

namespace miaolan {
namespace domain {
namespace {

FileKind kindFromSuffix(const QString &suffix)
{
    static const QSet<QString> kImages = {
        QStringLiteral("png"), QStringLiteral("jpg"),  QStringLiteral("jpeg"),
        QStringLiteral("gif"), QStringLiteral("bmp"),  QStringLiteral("webp"),
        QStringLiteral("svg"), QStringLiteral("tif"),  QStringLiteral("tiff"),
        QStringLiteral("ico"), QStringLiteral("heic")};
    static const QSet<QString> kVideos = {
        QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("avi"),
        QStringLiteral("mov"), QStringLiteral("wmv"), QStringLiteral("flv"),
        QStringLiteral("webm"), QStringLiteral("m4v"), QStringLiteral("mpg"),
        QStringLiteral("mpeg"), QStringLiteral("ts")};
    static const QSet<QString> kAudios = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("wav"),
        QStringLiteral("aac"), QStringLiteral("ogg"),  QStringLiteral("m4a"),
        QStringLiteral("wma"), QStringLiteral("ape")};
    static const QSet<QString> kArchives = {
        QStringLiteral("zip"), QStringLiteral("rar"), QStringLiteral("7z"),
        QStringLiteral("tar"), QStringLiteral("gz"),  QStringLiteral("bz2"),
        QStringLiteral("xz"),  QStringLiteral("tgz"), QStringLiteral("tbz2"),
        QStringLiteral("txz"), QStringLiteral("iso")};
    static const QSet<QString> kDocuments = {
        QStringLiteral("txt"), QStringLiteral("md"),  QStringLiteral("pdf"),
        QStringLiteral("doc"), QStringLiteral("docx"), QStringLiteral("xls"),
        QStringLiteral("xlsx"), QStringLiteral("ppt"), QStringLiteral("pptx"),
        QStringLiteral("odt"), QStringLiteral("ods"), QStringLiteral("odp"),
        QStringLiteral("csv"), QStringLiteral("rtf"), QStringLiteral("wps"),
        QStringLiteral("et"),  QStringLiteral("dps"), QStringLiteral("ofd"),
        QStringLiteral("epub")};

    if (kImages.contains(suffix)) {
        return FileKind::Image;
    }
    if (kVideos.contains(suffix)) {
        return FileKind::Video;
    }
    if (kAudios.contains(suffix)) {
        return FileKind::Audio;
    }
    if (kArchives.contains(suffix)) {
        return FileKind::Archive;
    }
    if (kDocuments.contains(suffix)) {
        return FileKind::Document;
    }
    return FileKind::Other;
}

QString suffixOf(const QString &name)
{
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot == name.size() - 1) {
        return QString();
    }
    return name.mid(dot + 1).toLower();
}

} // namespace

QString fileSuffixOf(const QString &name)
{
    return suffixOf(name);
}

FileKind kindOf(const FileEntry &entry)
{
    if (entry.isDir) {
        return FileKind::Folder;
    }
    const QString suffix = suffixOf(entry.name);
    FileTypeRule custom;
    if (!suffix.isEmpty() && activeFileTypeRuleForSuffix(suffix, &custom)) {
        return custom.kind;
    }
    return kindFromSuffix(suffix);
}

QString kindTitle(FileKind kind)
{
    switch (kind) {
    case FileKind::Folder:
        return QStringLiteral("文件夹");
    case FileKind::Document:
        return QStringLiteral("文档");
    case FileKind::Image:
        return QStringLiteral("图片");
    case FileKind::Video:
        return QStringLiteral("视频");
    case FileKind::Audio:
        return QStringLiteral("音频");
    case FileKind::Archive:
        return QStringLiteral("压缩包");
    case FileKind::Other:
        break;
    }
    return QStringLiteral("其他");
}

int kindRank(FileKind kind)
{
    switch (kind) {
    case FileKind::Folder:
        return 0;
    case FileKind::Document:
        return 1;
    case FileKind::Image:
        return 2;
    case FileKind::Video:
        return 3;
    case FileKind::Audio:
        return 4;
    case FileKind::Archive:
        return 5;
    case FileKind::Other:
        break;
    }
    return 6;
}

QString typeDescription(const FileEntry &entry)
{
    if (entry.isDir) {
        return QStringLiteral("文件夹");
    }
    const QString suffix = suffixOf(entry.name);
    if (suffix.isEmpty()) {
        return QStringLiteral("文件");
    }
    FileKind kind = kindFromSuffix(suffix);
    FileTypeRule custom;
    if (activeFileTypeRuleForSuffix(suffix, &custom)) {
        kind = custom.kind;
    }
    if (kind == FileKind::Other) {
        return QStringLiteral("%1 文件").arg(suffix.toUpper());
    }
    return QStringLiteral("%1 %2").arg(suffix.toUpper(), kindTitle(kind));
}

} // namespace domain
} // namespace miaolan
