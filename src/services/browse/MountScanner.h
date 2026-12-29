#pragma once

#include <QList>
#include <QString>

namespace miaolan {
namespace services {

// 系统挂载点分类结果：本地块设备、光驱与网络共享。
struct MountEntry {
    QString device;
    QString root;
    QString fsType;
    bool optical = false;
    bool network = false;
    bool ready = false;
};

// 扫描系统真实挂载点（/proc/mounts + QStorageInfo + gvfs 网络位置），
// 并在需要时按需挂载光驱或网络共享，供侧栏「设备」与「网络」分组使用。
class MountScanner
{
public:
    // 只扫描，不触发任何外部挂载命令。
    static QList<MountEntry> scan();

    // 发现有盘但未挂载的 /dev/sr* 时尝试自动挂载（udisksctl / gio），
    // 返回挂载点；无光驱或失败时返回空串。内置 5 秒节流避免频繁拉起进程。
    static QString ensureOpticalMounted(QString *error = nullptr);

    // 挂载网络位置（smb://、nfs://、dav://、ftp:// 等）到 gvfs，返回可浏览的本地路径。
    static QString mountNetworkLocation(const QString &url, QString *error = nullptr);

    // 目录当前可读（用于过滤空挂载点）。
    static bool isReadableDir(const QString &path);

    // 把网络 URL 归一化成 gio mount 可接受的规范形式；非法返回空串。
    static QString normalizeNetworkUrl(const QString &raw);
};

} // namespace services
} // namespace miaolan
