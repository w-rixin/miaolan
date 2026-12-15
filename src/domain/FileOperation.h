#pragma once

#include <QString>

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

} // namespace domain
} // namespace miaolan
