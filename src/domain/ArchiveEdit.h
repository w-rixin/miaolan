#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace miaolan {
namespace domain {

// 压缩包内单次编辑动作。path 一律为「包内相对路径」（'/' 分隔，相对压缩包根，无前导 '/'）：
//   CreateFolder / CreateFile：path 为父目录，name 为新建名称；
//   Rename：path 为原条目路径，name 为同层新名称；
//   Remove：path 为要删除的条目路径；
//   Import：path 为目标目录，source 为本地文件或文件夹路径。
enum class ArchiveEditKind { CreateFolder, CreateFile, Rename, Remove, Import };

struct ArchiveEditAction {
    ArchiveEditKind kind = ArchiveEditKind::CreateFolder;
    QString path;
    QString name;
    QString source;
    QByteArray content;
};

// 一次事务的编辑计划：archiveFile 为本地压缩包绝对路径，actions 按顺序应用。
struct ArchiveEditPlan {
    QString archiveFile;
    QList<ArchiveEditAction> actions;
};

} // namespace domain
} // namespace miaolan
