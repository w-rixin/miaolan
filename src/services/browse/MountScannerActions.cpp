#include "services/browse/MountScanner.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSet>
#include <QUrl>

#include <dirent.h>
#include <unistd.h>

#include <ctime>

namespace miaolan {
namespace services {
namespace {

constexpr int kProcessTimeoutMs = 3000;
constexpr int kOpticalProbeIntervalSecs = 5;

bool runUdisksMount(const QString &device)
{
    QProcess process;
    process.start(QStringLiteral("udisksctl"),
                  QStringList{QStringLiteral("mount"), QStringLiteral("-b"), device});
    if (!process.waitForFinished(kProcessTimeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }
    return process.exitCode() == 0;
}

bool runGioMount(const QString &target)
{
    QProcess process;
    process.start(QStringLiteral("gio"), QStringList{QStringLiteral("mount"), target});
    if (!process.waitForFinished(kProcessTimeoutMs * 2)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }
    return process.exitCode() == 0;
}

QStringList presentOpticalMounts()
{
    QStringList roots;
    for (const MountEntry &entry : MountScanner::scan()) {
        if (entry.optical && entry.ready) {
            roots.append(entry.root);
        }
    }
    return roots;
}

} // namespace

bool MountScanner::isReadableDir(const QString &path)
{
    if (path.isEmpty()) {
        return false;
    }
    DIR *dir = ::opendir(QFile::encodeName(path).constData());
    if (!dir) {
        return false;
    }
    ::closedir(dir);
    return true;
}

QString MountScanner::normalizeNetworkUrl(const QString &raw)
{
    QString url = raw.trimmed();
    if (url.isEmpty()) {
        return QString();
    }
    static const char *const kSchemes[] = {
        "smb://", "ftp://", "sftp://", "ftps://", "dav://", "davs://",
        "http://", "https://", "nfs://", "ssh://"
    };
    bool hasScheme = false;
    for (const char *scheme : kSchemes) {
        if (url.startsWith(QString::fromLatin1(scheme), Qt::CaseInsensitive)) {
            hasScheme = true;
            break;
        }
    }
    if (!hasScheme) {
        // 常见局域网写法 \\192.168.1.10\share 或 //192.168.1.10/share
        if (url.startsWith(QStringLiteral("\\\\")) || url.startsWith(QStringLiteral("//"))) {
            QString clean = url;
            clean.replace(QLatin1Char('\\'), QLatin1Char('/'));
            while (clean.startsWith(QStringLiteral("//"))) {
                clean.remove(0, 1);
            }
            url = QStringLiteral("smb://") + clean;
        } else {
            url = QStringLiteral("smb://") + url;
        }
    }
    const QUrl parsed(url);
    if (!parsed.isValid() || parsed.host().isEmpty()) {
        return QString();
    }
    return url;
}

QString MountScanner::ensureOpticalMounted(QString *error)
{
    // 已经有可读光驱挂载点，直接复用。
    const QStringList mounted = presentOpticalMounts();
    if (!mounted.isEmpty()) {
        return mounted.first();
    }
    static qint64 lastProbe = 0;
    const qint64 now = static_cast<qint64>(::time(nullptr));
    if (now - lastProbe < kOpticalProbeIntervalSecs) {
        return QString();
    }
    lastProbe = now;

    QDir sysBlock(QStringLiteral("/sys/block"));
    const QStringList devices = sysBlock.entryList(QStringList{QStringLiteral("sr*")},
                                                   QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &name : devices) {
        QFile sizeFile(sysBlock.filePath(name + QStringLiteral("/size")));
        if (!sizeFile.open(QIODevice::ReadOnly)) {
            continue;
        }
        const bool hasDisc = sizeFile.readAll().trimmed().toLongLong() > 0;
        sizeFile.close();
        if (!hasDisc) {
            continue;
        }
        const QString dev = QStringLiteral("/dev/") + name;
        if (runUdisksMount(dev) || runGioMount(dev)) {
            const QStringList after = presentOpticalMounts();
            if (!after.isEmpty()) {
                return after.first();
            }
        }
    }
    if (error) {
        *error = QStringLiteral("未能自动挂载光盘，请检查光盘是否已放入或由系统挂载");
    }
    return QString();
}

QString MountScanner::mountNetworkLocation(const QString &url, QString *error)
{
    const QString normalized = normalizeNetworkUrl(url);
    if (normalized.isEmpty()) {
        if (error) {
            *error = QStringLiteral("网络地址无效，请输入 smb://主机/共享 等地址");
        }
        return QString();
    }
    QSet<QString> beforeRoots;
    for (const MountEntry &entry : scan()) {
        if (entry.network) {
            beforeRoots.insert(entry.root);
        }
    }
    if (!runGioMount(normalized)) {
        if (error) {
            *error = QStringLiteral("挂载网络位置失败：%1").arg(normalized);
        }
        return QString();
    }
    const QList<MountEntry> after = scan();
    for (const MountEntry &entry : after) {
        if (entry.network && entry.ready && !beforeRoots.contains(entry.root)) {
            return entry.root;
        }
    }
    for (const MountEntry &entry : after) {
        if (entry.network && entry.ready) {
            return entry.root;
        }
    }
    if (error) {
        *error = QStringLiteral("已连接 %1，但系统尚未暴露挂载目录").arg(normalized);
    }
    return QString();
}

} // namespace services
} // namespace miaolan
