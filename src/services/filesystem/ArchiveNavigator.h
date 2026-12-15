#pragma once

#include "domain/FileEntry.h"

#include <QList>
#include <QString>

namespace miaolan {
namespace services {

// 压缩包只读浏览的伪路径工具与目录映射：
//   伪路径语法 archive:<本地压缩包绝对路径>!/<包内相对目录>（根目录 inner 为空）。
//   目录映射把包内完整条目路径折叠为当前层的直接子项（隐式目录合成 isDir 项）。
class ArchiveNavigator
{
public:
    static bool isArchivePath(const QString &path);
    static bool isArchiveFileName(const QString &name);
    // 由压缩包文件名推导解压目标文件夹名（去掉 .tar.gz/.tgz/.zip/.7z 等归档后缀）。
    static QString stripArchiveSuffix(const QString &fileName);

    static QString makePath(const QString &archiveFile, const QString &innerDir);
    static bool parsePath(const QString &pseudoPath, QString *archiveFile, QString *innerDir);
    static QString parentPath(const QString &pseudoPath);

    // 把包内完整路径解析到伪路径（用于定位/打开所在位置）。
    static QString pathForEntry(const QString &archiveFile, const QString &entryPath);

    static bool listDirectory(const QString &pseudoPath, QList<domain::FileEntry> *entries,
                              QString *error);
};

} // namespace services
} // namespace miaolan
