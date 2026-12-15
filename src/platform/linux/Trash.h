#pragma once

#include <QString>

namespace miaolan {
namespace platform {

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
};

} // namespace platform
} // namespace miaolan
