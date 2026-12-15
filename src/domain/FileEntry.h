#pragma once

#include <QString>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 目录中的单个条目（紧凑结构，列表模型直接持有）。
// 目录与非常规文件的 size 为 0；modifiedSecs 为 epoch 秒。
struct FileEntry {
    QString name;
    bool isDir = false;
    bool isSymlink = false;
    bool isHidden = false;
    qint64 size = 0;
    qint64 modifiedSecs = 0;
};

} // namespace domain
} // namespace miaolan
