#pragma once

#include <QObject>
#include <QString>

class QSocketNotifier;
class QTimer;

namespace miaolan {
namespace platform {

// 监视单个本地目录（M1 当前目录自动刷新）。
// 事件经由 200ms 防抖合并后发出 directoryChanged()；溢出/自删除同样触发刷新。
class InotifyWatcher : public QObject
{
    Q_OBJECT

public:
    explicit InotifyWatcher(QObject *parent = nullptr);
    ~InotifyWatcher() override;

    // 切换监视目录；相同路径不重启监视。失败/不可读时停止监视（不报错）。
    void watchPath(const QString &path);
    void stop();

    QString watchedPath() const { return m_path; }

signals:
    void directoryChanged();

private slots:
    void onSocketActivated();

private:
    void closeWatch();
    void startDebounce();

    int m_inotifyFd = -1;
    int m_watchDescriptor = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_debounce = nullptr;
    QString m_path;
};

} // namespace platform
} // namespace miaolan
