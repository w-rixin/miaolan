#pragma once

#include "domain/DuplicateModels.h"
#include "domain/FindModels.h"

#include <QObject>
#include <QString>
#include <QVector>

#include <atomic>
#include <memory>

class QThreadPool;

namespace miaolan {
namespace services {

// 重复文件查找服务：递归收集文件（跳过隐藏项/排除规则/符号链接，可按最小大小过滤）→
// 按大小分组 → 组内先比前 4KB SHA-256 → 超过 4KB 再比完整 SHA-256，输出至少 2 个文件的重复组。
// 后台线程执行、可取消，进度与结果经信号回到主线程。
class DuplicateFinder : public QObject
{
    Q_OBJECT

public:
    static constexpr qint64 kHeadBytes = 4096;
    static constexpr int kProgressInterval = 64;

    explicit DuplicateFinder(QObject *parent = nullptr);
    ~DuplicateFinder() override;

    // 返回请求号；参数非法或已有任务运行时立即发出 failed。
    quint64 start(const domain::DuplicateQuery &query);
    void cancel();
    bool isRunning() const;

signals:
    void progress(quint64 requestId, int scannedFiles, int candidateFiles,
                  const QString &currentPath);
    void finished(quint64 requestId,
                  const QVector<miaolan::domain::DuplicateGroup> &groups, int scannedFiles,
                  bool cancelled, qint64 elapsedMs);
    void failed(quint64 requestId, const QString &error);

private:
    void performQuery(quint64 requestId, const domain::DuplicateQuery &query);

    QThreadPool *m_pool = nullptr;
    std::shared_ptr<std::atomic_bool> m_alive;
    std::shared_ptr<std::atomic_bool> m_cancel;
    std::shared_ptr<std::atomic_bool> m_running;
    quint64 m_nextId = 0;
};

} // namespace services
} // namespace miaolan
