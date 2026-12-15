#include "platform/linux/InotifyTreeWatcher.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSocketNotifier>
#include <QTimer>

#include <cerrno>
#include <cstring>
#include <sys/inotify.h>
#include <unistd.h>

namespace miaolan {
namespace platform {
namespace {

constexpr int kDebounceMs = 250;
constexpr uint32_t kWatchMask = IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO
                                | IN_CLOSE_WRITE | IN_ATTRIB | IN_DELETE_SELF | IN_MOVE_SELF
                                | IN_ONLYDIR;

QString joinChild(const QString &dir, const QString &name)
{
    if (dir.endsWith(QLatin1Char('/'))) {
        return dir + name;
    }
    return dir + QLatin1Char('/') + name;
}

QString parentOf(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return QStringLiteral("/");
    }
    return path.left(slash);
}

} // namespace

InotifyTreeWatcher::InotifyTreeWatcher(QObject *parent)
    : QObject(parent), m_debounce(new QTimer(this))
{
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(kDebounceMs);
    connect(m_debounce, &QTimer::timeout, this, &InotifyTreeWatcher::onDebounceTimeout);

    m_inotifyFd = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (m_inotifyFd < 0) {
        qWarning().noquote() << QStringLiteral("[watch-tree] inotify_init1 失败：%1")
                                    .arg(QString::fromLocal8Bit(std::strerror(errno)));
    }
}

InotifyTreeWatcher::~InotifyTreeWatcher()
{
    removeAllWatches();
    if (m_inotifyFd >= 0) {
        ::close(m_inotifyFd);
        m_inotifyFd = -1;
    }
}

void InotifyTreeWatcher::stop()
{
    if (m_notifier) {
        m_notifier->setEnabled(false);
    }
    if (m_debounce) {
        m_debounce->stop();
    }
    removeAllWatches();
    m_roots.clear();
    m_pendingDirs.clear();
    m_rescanPending = false;
}

void InotifyTreeWatcher::setRoots(const QStringList &roots, const QStringList &excludes)
{
    stop();
    m_excludes.clear();
    for (const QString &raw : excludes) {
        const QString pattern = raw.trimmed();
        if (pattern.isEmpty()) {
            continue;
        }
        ExcludeRule rule;
        rule.pattern = pattern;
        rule.wildcard = pattern.contains(QLatin1Char('*')) || pattern.contains(QLatin1Char('?'));
        if (rule.wildcard) {
            rule.regex = QRegularExpression(
                QRegularExpression::wildcardToRegularExpression(pattern),
                QRegularExpression::CaseInsensitiveOption);
        }
        m_excludes.append(rule);
    }

    for (const QString &raw : roots) {
        const QString root = QDir(raw).canonicalPath();
        if (!root.isEmpty() && QFileInfo(root).isDir() && !m_roots.contains(root)) {
            m_roots.append(root);
        }
    }
    if (m_inotifyFd < 0 || m_roots.isEmpty()) {
        return;
    }

    if (!m_notifier) {
        m_notifier = new QSocketNotifier(m_inotifyFd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this,
                &InotifyTreeWatcher::onSocketActivated);
    }
    m_notifier->setEnabled(true);
    for (const QString &root : m_roots) {
        addWatchRecursive(root);
    }
}

void InotifyTreeWatcher::removeAllWatches()
{
    for (auto it = m_watchPaths.constBegin(); it != m_watchPaths.constEnd(); ++it) {
        if (m_inotifyFd >= 0) {
            ::inotify_rm_watch(m_inotifyFd, it.key());
        }
    }
    m_watchPaths.clear();
}

bool InotifyTreeWatcher::addWatch(const QString &dirPath)
{
    if (m_inotifyFd < 0 || dirPath.isEmpty()) {
        return false;
    }
    const QByteArray encoded = QFile::encodeName(dirPath);
    const int descriptor = ::inotify_add_watch(m_inotifyFd, encoded.constData(), kWatchMask);
    if (descriptor < 0) {
        return false;
    }
    m_watchPaths.insert(descriptor, dirPath);
    return true;
}

bool InotifyTreeWatcher::addWatchRecursive(const QString &dirPath)
{
    if (!QFileInfo(dirPath).isDir()) {
        return false;
    }
    if (!addWatch(dirPath)) {
        return false;
    }
    QDir directory(dirPath);
    const QFileInfoList infos =
        directory.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
                                QDir::Name);
    for (const QFileInfo &info : infos) {
        if (info.isSymLink()) {
            continue;
        }
        const QString childPath = info.absoluteFilePath();
        const QString *root = rootFor(childPath);
        if (root != nullptr && isExcludedDir(childPath, *root)) {
            continue;
        }
        addWatchRecursive(childPath);
    }
    return true;
}

void InotifyTreeWatcher::removeWatchesUnder(const QString &dirPath)
{
    if (dirPath.isEmpty()) {
        return;
    }
    const QString prefix = dirPath + QLatin1Char('/');
    QVector<int> stale;
    for (auto it = m_watchPaths.constBegin(); it != m_watchPaths.constEnd(); ++it) {
        if (it.value() == dirPath || it.value().startsWith(prefix)) {
            stale.append(it.key());
        }
    }
    for (int descriptor : stale) {
        if (m_inotifyFd >= 0) {
            ::inotify_rm_watch(m_inotifyFd, descriptor);
        }
        m_watchPaths.remove(descriptor);
    }
}

const QString *InotifyTreeWatcher::rootFor(const QString &dirPath) const
{
    for (const QString &root : m_roots) {
        if (dirPath == root || dirPath.startsWith(root + QLatin1Char('/'))) {
            return &root;
        }
    }
    return nullptr;
}

bool InotifyTreeWatcher::isExcludedDir(const QString &dirPath, const QString &root) const
{
    if (dirPath == root) {
        return false;
    }
    const QString prefix = root + QLatin1Char('/');
    const QString rel = dirPath.startsWith(prefix) ? dirPath.mid(prefix.size()) : dirPath;
    const QStringList parts = rel.split(QLatin1Char('/'), QString::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part.startsWith(QLatin1Char('.'))) {
            return true;
        }
        for (const ExcludeRule &rule : m_excludes) {
            if (part.compare(rule.pattern, Qt::CaseInsensitive) == 0
                || part.contains(rule.pattern, Qt::CaseInsensitive)
                || (rule.wildcard && rule.regex.match(part).hasMatch())) {
                return true;
            }
        }
    }
    return false;
}

void InotifyTreeWatcher::onSocketActivated()
{
    alignas(inotify_event) char buffer[8192];
    bool gotEvent = false;
    for (;;) {
        const ssize_t length = ::read(m_inotifyFd, buffer, sizeof(buffer));
        if (length <= 0) {
            break;
        }
        gotEvent = true;
        ssize_t offset = 0;
        while (offset < length) {
            const auto *event = reinterpret_cast<const struct inotify_event *>(buffer + offset);
            offset += static_cast<ssize_t>(sizeof(struct inotify_event) + event->len);
            if ((event->mask & IN_Q_OVERFLOW) != 0) {
                m_rescanPending = true;
                continue;
            }
            const auto it = m_watchPaths.constFind(event->wd);
            if (it == m_watchPaths.constEnd()) {
                continue;
            }
            const QString dir = it.value();
            const QString name = event->len > 0 ? QFile::decodeName(QByteArray(event->name))
                                                : QString();
            const QString childPath = name.isEmpty() ? dir : joinChild(dir, name);
            const bool isDir = (event->mask & IN_ISDIR) != 0;

            if ((event->mask & (IN_DELETE_SELF | IN_MOVE_SELF)) != 0) {
                m_pendingDirs.insert(parentOf(dir));
                if (m_roots.contains(dir)) {
                    m_rescanPending = true;
                }
            }
            if ((event->mask & (IN_CREATE | IN_MOVED_TO)) != 0 && isDir && !name.isEmpty()) {
                addWatchRecursive(childPath);
            }
            if ((event->mask & (IN_DELETE | IN_MOVED_FROM)) != 0 && isDir && !name.isEmpty()) {
                removeWatchesUnder(childPath);
            }
            if ((event->mask & IN_IGNORED) != 0) {
                // 只有目录确实不存在时才移除映射；避免 wd 被复用后误删新监视。
                const auto current = m_watchPaths.constFind(event->wd);
                if (current != m_watchPaths.constEnd() && !QFileInfo(current.value()).isDir()) {
                    m_watchPaths.remove(event->wd);
                }
            } else if (!dir.isEmpty()) {
                m_pendingDirs.insert(dir);
            }
        }
    }
    if (gotEvent && m_debounce) {
        m_debounce->start();
    }
}

void InotifyTreeWatcher::onDebounceTimeout()
{
    if (m_rescanPending) {
        m_rescanPending = false;
        m_pendingDirs.clear();
        emit rescanRequired();
        return;
    }
    if (m_pendingDirs.isEmpty()) {
        return;
    }
    QStringList dirs = m_pendingDirs.values();
    m_pendingDirs.clear();
    dirs.sort();
    emit directoriesChanged(dirs);
}

} // namespace platform
} // namespace miaolan
