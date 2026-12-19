#pragma once

#include <QString>
#include <QVector>

namespace miaolan {
namespace platform {

// 回收站中的一个项目：info 文件完整路径、显示名、原路径、删除时间。
struct TrashItem {
    QString infoPath;
    QString name;
    QString originalPath;
    QString deletionDate;
};

struct TrashResult {
    bool ok = false;
    QString trashedPath;
    QString infoPath;
    QString error;
};

// freedesktop 回收站：~/.local/share/Trash/{files,info}。
// 删除 = 把项目移入 files/ 并写 info/<name>.trashinfo（记录原路径与删除时间）；
// 还原 = 依据 .trashinfo 移回原路径。跨设备时退化为复制后删除。
class Trash
{
public:
    static QString filesDir();
    static QString infoDir();

    static TrashResult moveToTrash(const QString &path);

    // 把 .trashinfo 对应的回收站项目还原到原路径。
    static bool restore(const QString &infoPath, QString *restoredPath, QString *error);

    // 列出回收站中的全部项目（按删除时间倒序）；info 目录不存在时返回空列表。
    static QVector<TrashItem> listItems();
    // 永久删除一个回收站项目（同时删除 files 中的实体与 info 文件）。
    static bool permanentDelete(const QString &infoPath, QString *error);
    // 清空回收站（删除 files 与 info 下所有项目），返回删除数量，失败写入 error。
    static int empty(QString *error);
};

} // namespace platform
} // namespace miaolan
