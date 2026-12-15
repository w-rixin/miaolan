#pragma once

#include <QString>
#include <QtGlobal>

#include <functional>

namespace miaolan {
namespace services {
namespace fileops {

// 底层 IO 钩子：取消检查、暂停等待、已传输字节增量回报。
struct IOControl {
    std::function<bool()> cancelled;
    std::function<void()> waitIfPaused;
    std::function<void(qint64)> onBytes;
};

// lstat 语义判断路径是否存在（不跟随符号链接）。
bool pathExists(const QString &path);

// 递归统计普通文件字节总和（不跟随符号链接）；出错返回已统计部分。
qint64 totalSize(const QString &path);

// 复制单个条目（文件/目录/符号链接；不跟随符号链接）。
// 文件复制先写同目录临时文件 ".miaolan-part-<pid>" 再原子改名；失败或取消时清理临时文件。
// 目录合并到已存在的目标目录（覆盖同名文件）。
bool copyEntry(const QString &source, const QString &target, const IOControl &control,
               QString *error);

// 移动条目：优先 rename（同设备原子）；EXDEV 跨设备时复制后删除源。
bool moveEntry(const QString &source, const QString &target, const IOControl &control,
               QString *error);

// 递归删除条目（不跟随符号链接）。
bool removeEntry(const QString &path, QString *error);

} // namespace fileops
} // namespace services
} // namespace miaolan
