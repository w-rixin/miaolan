#pragma once

#include <QString>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 单个路径的属性快照（lstat 语义，不跟随符号链接）。
struct EntryProperties {
    QString path;
    QString name;
    QString error;
    bool exists = false;
    bool isDir = false;
    bool isSymlink = false;
    qint64 size = 0;
    qint64 modifiedSecs = 0;
    quint32 mode = 0;
    QString owner;
    QString group;
    QString linkTarget;
};

} // namespace domain
} // namespace miaolan
