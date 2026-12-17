#pragma once

#include "domain/ArchiveEdit.h"

#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 文件操作类型（OperationEngine 队列任务）。
enum class OpKind {
    Copy,
    Move,
    Rename,
    Trash,
    DeleteForever,
    NewFolder,
    NewFile,
    BatchRename,
    ExtractArchive,
    ArchiveEdit,
    Undo,
};

// 目标已存在时的处理策略；Ask 表示交给 UI 弹窗决定。
enum class ConflictChoice {
    Ask,
    Overwrite,
    Skip,
    RenameNew,
};

inline bool isResolvedChoice(ConflictChoice choice)
{
    return choice != ConflictChoice::Ask;
}

// 操作队列快照项：供任务队列面板与文件操作门面展示运行中/排队中的任务。
struct OperationTaskInfo {
    quint64 id = 0;
    QString description;
    bool active = false;
    bool paused = false;
};

// 操作历史记录项：任务完成后留档，供「操作历史」面板查看与重试。
struct OperationRecord {
    quint64 id = 0;
    QString description;
    QString time;          // 本地化时间字符串
    bool success = false;
    bool cancelled = false;
    QString error;
    OpKind kind = OpKind::Copy; // 用于重试；Undo 不重试
    QStringList sources;        // 重试所需原始参数
    QString destination;
    QString newName;
    QStringList newNames;
};

} // namespace domain
} // namespace miaolan
