#include "services/browse/MountScanner.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QStorageInfo>

#include <algorithm>
#include <unistd.h>

namespace miaolan {
namespace services {
namespace {

bool isReservedLocalRoot(const QString &root)
{
    if (root == QStringLiteral("/")) {
        return false;
    }
    static const char *const kReserved[] = {
        "/boot", "/run", "/snap", "/proc", "/sys", "/dev",
        "/tmp", "/var", "/etc", "/usr", "/opt", "/lib", "/bin", "/sbin"
    };
    for (const char *prefix : kReserved) {
        if (root.startsWith(QString::fromLatin1(prefix))) {
            return true;
        }
    }
    return false;
}

bool isVirtualFs(const QString &fsType)
{
    if (fsType.isEmpty()) {
        return true;
    }
    static const char *const kVirtual[] = {
        "squashfs", "overlay", "overlayfs", "tmpfs", "devtmpfs", "proc", "sysfs",
        "efivarfs", "autofs", "securityfs", "debugfs", "tracefs", "devpts",
        "mqueue", "binfmt_misc", "pstore", "bpf", "configfs", "hugetlbfs",
        "rpc_pipefs", "fusectl", "fuse.gvfsd-fuse"
    };
    for (const char *name : kVirtual) {
        if (fsType == QString::fromLatin1(name)) {
            return true;
        }
    }
    return fsType.startsWith(QStringLiteral("cgroup"))
           || fsType.startsWith(QStringLiteral("fuse.gvfsd"));
}

bool isLocalBlockDevice(const QString &device)
{
    static const char *const kPrefixes[] = {
        "/dev/sd", "/dev/hd", "/dev/vd", "/dev/nvme", "/dev/mmcblk",
        "/dev/mapper/", "/dev/dm-"
    };
    for (const char *prefix : kPrefixes) {
        if (device.startsWith(QString::fromLatin1(prefix))) {
            return true;
        }
    }
    return false;
}

bool isOpticalDevice(const QString &device, const QString &fsType)
{
    return device.startsWith(QStringLiteral("/dev/sr"))
           || fsType == QStringLiteral("iso9660")
           || fsType == QStringLiteral("udf");
}

bool isNetworkFs(const QString &device, const QString &fsType, const QString &root)
{
    if (fsType.contains(QStringLiteral("cifs"))
        || fsType.contains(QStringLiteral("smb"))
        || fsType.contains(QStringLiteral("nfs"))
        || fsType.contains(QStringLiteral("dav"))
        || fsType.contains(QStringLiteral("ftp"))
        || fsType.contains(QStringLiteral("sshfs"))
        || fsType.contains(QStringLiteral("gvfs"))) {
        return true;
    }
    if (device.startsWith(QStringLiteral("//"))
        || device.contains(QStringLiteral("://"))
        || (device.contains(QLatin1Char(':')) && !device.startsWith(QStringLiteral("/dev/")))) {
        return true;
    }
    if (root.toLower().contains(QStringLiteral("/gvfs/"))) {
        static const char *const kSchemes[] = {
            "smb:", "ftp:", "sftp:", "dav:", "http:", "https:", "ssh:", "afp:", "nfs:"
        };
        const QString name = QFileInfo(root).fileName().toLower();
        for (const char *scheme : kSchemes) {
            if (name.startsWith(QString::fromLatin1(scheme))) {
                return true;
            }
        }
    }
    return false;
}

QString unescapeMountField(const QString &raw)
{
    QString out;
    out.reserve(raw.size());
    for (int i = 0; i < raw.size(); ++i) {
        if (raw.at(i) == QLatin1Char('\\') && i + 3 < raw.size()) {
            const QString code = raw.mid(i + 1, 3);
            bool ok = false;
            const int value = code.toInt(&ok, 8);
            if (ok && value > 0 && value < 256) {
                out.append(QLatin1Char(value));
                i += 3;
                continue;
            }
        }
        out.append(raw.at(i));
    }
    return out;
}

QList<MountEntry> parseProcMounts()
{
    QList<MountEntry> result;
    QFile file(QStringLiteral("/proc/mounts"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return result;
    }
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        const QStringList fields = line.split(QLatin1Char(' '), QString::SkipEmptyParts);
        if (fields.size() < 3) {
            continue;
        }
        MountEntry entry;
        entry.device = unescapeMountField(fields.at(0));
        entry.root = unescapeMountField(fields.at(1));
        entry.fsType = QString::fromLatin1(fields.at(2)).toLower();
        entry.optical = isOpticalDevice(entry.device, entry.fsType);
        entry.network = !entry.optical
                        && isNetworkFs(entry.device, entry.fsType, entry.root);
        entry.ready = MountScanner::isReadableDir(entry.root);
        result.append(entry);
    }
    return result;
}

// gvfs 把网络位置挂在 /run/user/<uid>/gvfs/<scheme-host-share> 下，
// 文件系统类型都是 fuse.gvfsd-fuse，需单独枚举子目录才能识别。
QList<MountEntry> scanGvfsLocations()
{
    QList<MountEntry> result;
    const QString gvfsRoot = QStringLiteral("/run/user/%1/gvfs").arg(::getuid());
    QDir dir(gvfsRoot);
    if (!dir.exists()) {
        return result;
    }
    static const char *const kSchemes[] = {
        "smb:", "ftp:", "sftp:", "dav:", "http:", "https:", "ssh:", "afp:", "nfs:"
    };
    const QStringList names = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &name : names) {
        const QString lower = name.toLower();
        bool network = false;
        for (const char *scheme : kSchemes) {
            if (lower.startsWith(QString::fromLatin1(scheme))) {
                network = true;
                break;
            }
        }
        if (!network) {
            continue;
        }
        MountEntry entry;
        entry.device = name;
        entry.root = dir.filePath(name);
        // 标记为 gvfs 而非 fuse.gvfsd-fuse，避免被虚拟文件系统过滤规则剔除。
        entry.fsType = QStringLiteral("gvfs");
        entry.network = true;
        entry.ready = MountScanner::isReadableDir(entry.root);
        result.append(entry);
    }
    return result;
}

void appendUniqueEntry(QList<MountEntry> &list, const MountEntry &entry)
{
    for (const MountEntry &existing : list) {
        if (existing.root == entry.root) {
            return;
        }
    }
    list.append(entry);
}

} // namespace

QList<MountEntry> MountScanner::scan()
{
    QList<MountEntry> entries = parseProcMounts();
    for (const MountEntry &entry : scanGvfsLocations()) {
        appendUniqueEntry(entries, entry);
    }
    // QStorageInfo 补充 /proc/mounts 未列出或表达不同的卷（如 udisks2 挂载点）。
    QHash<QString, qint64> capacityByRoot;
    for (const QStorageInfo &volume : QStorageInfo::mountedVolumes()) {
        if (!volume.isValid()) {
            continue;
        }
        const QString root = volume.rootPath();
        if (root.isEmpty()) {
            continue;
        }
        capacityByRoot.insert(root, volume.bytesTotal());
        MountEntry entry;
        entry.device = volume.device();
        entry.root = root;
        entry.fsType = QString::fromLatin1(volume.fileSystemType()).toLower();
        entry.optical = isOpticalDevice(entry.device, entry.fsType);
        entry.network = !entry.optical
                        && isNetworkFs(entry.device, entry.fsType, entry.root);
        entry.ready = volume.isReady() && isReadableDir(root);
        appendUniqueEntry(entries, entry);
    }

    QList<MountEntry> filtered;
    QSet<QString> seenDevices;
    std::sort(entries.begin(), entries.end(),
              [](const MountEntry &a, const MountEntry &b) {
                  if ((a.root == QStringLiteral("/")) != (b.root == QStringLiteral("/"))) {
                      return a.root == QStringLiteral("/");
                  }
                  return a.root.size() < b.root.size();
              });
    for (const MountEntry &entry : entries) {
        if (isVirtualFs(entry.fsType)) {
            continue;
        }
        if (!entry.optical && !entry.network && !isLocalBlockDevice(entry.device)) {
            continue;
        }
        if (!entry.optical && !entry.network && isReservedLocalRoot(entry.root)) {
            continue;
        }
        // 光驱与网络共享不做容量过滤：部分 iso9660/cifs 挂载 bytesTotal 为 0 但仍可读。
        if (!entry.optical && !entry.network && capacityByRoot.value(entry.root, -1) == 0) {
            continue;
        }
        if (!entry.device.isEmpty() && seenDevices.contains(entry.device)
            && !entry.optical && !entry.network) {
            continue;
        }
        if (!entry.device.isEmpty()) {
            seenDevices.insert(entry.device);
        }
        filtered.append(entry);
    }
    return filtered;
}

} // namespace services
} // namespace miaolan
