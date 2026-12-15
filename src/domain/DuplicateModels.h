#pragma once

#include <QMetaType>
#include <QString>
#include <QVector>
#include <QtGlobal>

namespace miaolan {
namespace domain {

struct DuplicateFile {
    QString absPath;
    qint64 size = 0;
    qint64 mtime = 0;
};

// 一个重复文件组：size 相同且完整 SHA-256 相同，至少 2 个文件。
struct DuplicateGroup {
    qint64 size = 0;
    QString hash; // 完整 SHA-256（十六进制小写）
    QVector<DuplicateFile> files;
};

} // namespace domain
} // namespace miaolan

Q_DECLARE_METATYPE(miaolan::domain::DuplicateGroup)
Q_DECLARE_METATYPE(QVector<miaolan::domain::DuplicateGroup>)
