#include "platform/linux/InotifyWatcher.h"

#include <QDebug>
#include <QFile>
#include <QSocketNotifier>
#include <QTimer>

#include <cerrno>
#include <cstring>
#include <sys/inotify.h>
#include <unistd.h>

namespace miaolan {
namespace platform {
namespace {

constexpr int kDebounceMs = 200;
constexpr uint32_t kWatchMask = IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO
                                | IN_MODIFY | IN_ATTRIB | IN_CLOSE_WRITE | IN_DELETE_SELF
                                | IN_MOVE_SELF | IN_ONLYDIR;

} // namespace

InotifyWatcher::InotifyWatcher(QObject *parent)
    : QObject(parent),
      m_debounce(new QTimer(this))
{
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(kDebounceMs);
    connect(m_debounce, &QTimer::timeout, this, &InotifyWatcher::directoryChanged);

    m_inotifyFd = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (m_inotifyFd < 0) {
        qWarning().noquote() << QStringLiteral("[watch] inotify_init1 失败：%1")
                                    .arg(QString::fromLocal8Bit(std::strerror(errno)));
    }
}

InotifyWatcher::~InotifyWatcher()
{
    closeWatch();
    if (m_inotifyFd >= 0) {
        ::close(m_inotifyFd);
        m_inotifyFd = -1;
    }
}

void InotifyWatcher::watchPath(const QString &path)
{
    if (path == m_path && m_watchDescriptor >= 0) {
        return;
    }
    closeWatch();
    m_path = path;
    if (m_inotifyFd < 0 || path.isEmpty()) {
        return;
    }

    const QByteArray encoded = QFile::encodeName(path);
    const int descriptor = ::inotify_add_watch(m_inotifyFd, encoded.constData(), kWatchMask);
    if (descriptor < 0) {
        m_path.clear();
        return;
    }
    m_watchDescriptor = descriptor;

    if (!m_notifier) {
        m_notifier = new QSocketNotifier(m_inotifyFd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this,
                &InotifyWatcher::onSocketActivated);
    }
    m_notifier->setEnabled(true);
}

void InotifyWatcher::stop()
{
    closeWatch();
    m_path.clear();
}

void InotifyWatcher::closeWatch()
{
    if (m_notifier) {
        m_notifier->setEnabled(false);
    }
    if (m_debounce) {
        m_debounce->stop();
    }
    if (m_watchDescriptor >= 0 && m_inotifyFd >= 0) {
        ::inotify_rm_watch(m_inotifyFd, m_watchDescriptor);
        m_watchDescriptor = -1;
    }
}

void InotifyWatcher::startDebounce()
{
    m_debounce->start();
}

void InotifyWatcher::onSocketActivated()
{
    alignas(inotify_event) char buffer[4096];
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
            // 目录被删除/卸载：监视失效，先发刷新让上层看到错误；上层重新 watchPath 时再挂。
            if ((event->mask & (IN_DELETE_SELF | IN_MOVE_SELF | IN_IGNORED)) != 0) {
                closeWatch();
                m_path.clear();
                startDebounce();
                return;
            }
        }
    }

    if (gotEvent) {
        startDebounce();
    }
}

} // namespace platform
} // namespace miaolan
