#pragma once

#include "domain/FileEntry.h"

#include <QList>
#include <QObject>
#include <QString>
#include <atomic>
#include <memory>

namespace miaolan {
namespace services {

// 后台目录枚举：线程池执行 opendir/fstatat，完成后回到对象所属线程发 loadFinished。
// 调用方以 requestId 判断结果是否过期。
class DirectoryLoader : public QObject
{
    Q_OBJECT

public:
    explicit DirectoryLoader(QObject *parent = nullptr);
    ~DirectoryLoader() override;

    // 进程内唯一请求号，避免多个调用方/面板之间 requestId 碰撞。
    static quint64 nextRequestId();

    void requestLoad(quint64 requestId, const QString &path);

signals:
    void loadFinished(quint64 requestId, const QString &path,
                      const QList<miaolan::domain::FileEntry> &entries, const QString &error);

private:
    std::shared_ptr<std::atomic_bool> m_alive;
};

} // namespace services
} // namespace miaolan
