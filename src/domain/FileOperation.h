#pragma once

#include <QString>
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

} // namespace domain
} // namespace miaolan
