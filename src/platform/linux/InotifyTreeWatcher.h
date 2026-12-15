#pragma once

#include <QHash>
#include <QObject>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

class QSocketNotifier;
class QTimer;

namespace miaolan {
namespace platform {

// 递归 inotify 监视器（快速检索增量索引使用）：监听一组本地根目录及其子目录。
// 事件按 250ms 防抖合并，发出 directoriesChanged(发生变化的父目录列表)；
// 队列溢出、根目录被移走/删除时发出 rescanRequired()。隐藏项与排除规则命中的目录不挂监视。
class InotifyTreeWatcher : public QObject
{
    Q_OBJECT

public:
    explicit InotifyTreeWatcher(QObject *parent = nullptr);
    ~InotifyTreeWatcher() override;

    void setRoots(const QStringList &roots, const QStringList &excludes = QStringList());
    QStringList roots() const { return m_roots; }
    void stop();

signals:
    void directoriesChanged(const QStringList &directories);
    void rescanRequired();

private slots:
    void onSocketActivated();
    void onDebounceTimeout();

private:
    struct ExcludeRule {
        QString pattern;
        bool wildcard = false;
        QRegularExpression regex;
    };

    void removeAllWatches();
    bool addWatch(const QString &dirPath);
    bool addWatchRecursive(const QString &dirPath);
    void removeWatchesUnder(const QString &dirPath);
    bool isExcludedDir(const QString &dirPath, const QString &root) const;
    const QString *rootFor(const QString &dirPath) const;

    int m_inotifyFd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_debounce = nullptr;
    QStringList m_roots;
    QVector<ExcludeRule> m_excludes;
    QHash<int, QString> m_watchPaths; // wd -> 目录绝对路径
    QSet<QString> m_pendingDirs;
    bool m_rescanPending = false;
};

} // namespace platform
} // namespace miaolan
