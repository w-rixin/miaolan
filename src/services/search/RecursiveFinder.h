#pragma once

#include "domain/FindModels.h"
#include "domain/SearchModels.h"

#include <QObject>
#include <QString>
#include <QVector>

#include <atomic>
#include <memory>

class QThreadPool;

namespace miaolan {
namespace services {

// 递归查找服务（M4 §5.6 C）：后台线程遍历，不跟进符号链接，跳过隐藏项与排除规则，
// 结果按 ~200 条一批流式回传，可取消。单任务串行（新的 start 在运行中会被拒绝）。
class RecursiveFinder : public QObject
{
    Q_OBJECT

public:
    static constexpr int kBatchSize = 200;

    explicit RecursiveFinder(QObject *parent = nullptr);
    ~RecursiveFinder() override;

    // 返回请求号；若参数非法或已有任务在运行，会立即发出 failed。
    quint64 start(const domain::RecursiveQuery &query);
    void cancel();
    bool isRunning() const;

signals:
    void batchReady(quint64 requestId, const QVector<miaolan::domain::SearchResult> &results,
                    int scanned, int matched);
    void finished(quint64 requestId, int matched, bool cancelled, bool truncated,
                  qint64 elapsedMs);
    void failed(quint64 requestId, const QString &error);

private:
    void performQuery(quint64 requestId, const domain::RecursiveQuery &query);

    QThreadPool *m_pool = nullptr;
    std::shared_ptr<std::atomic_bool> m_alive;
    std::shared_ptr<std::atomic_bool> m_cancel;
    std::shared_ptr<std::atomic_bool> m_running;
    quint64 m_nextId = 0;
};

} // namespace services
} // namespace miaolan
