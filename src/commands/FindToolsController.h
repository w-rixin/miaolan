#pragma once

#include "domain/DuplicateModels.h"
#include "domain/FindModels.h"
#include "domain/SearchModels.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace miaolan {
namespace services {
class DuplicateFinder;
class RecursiveFinder;
}
namespace commands {

// 查找工具命令层控制器：统一转发递归查找与重复文件查找的进度、结果与失败信号。
// UI 只依赖本控制器，不直接接触查找服务。
class FindToolsController : public QObject
{
    Q_OBJECT

public:
    explicit FindToolsController(QObject *parent = nullptr);
    ~FindToolsController() override;

    static QStringList defaultExcludes();

    quint64 startRecursive(const domain::RecursiveQuery &query);
    void cancelRecursive();
    bool isRecursiveRunning() const;

    quint64 startDuplicate(const domain::DuplicateQuery &query);
    void cancelDuplicate();
    bool isDuplicateRunning() const;

signals:
    void recursiveBatch(quint64 requestId,
                        const QVector<miaolan::domain::SearchResult> &results, int scanned,
                        int matched);
    void recursiveFinished(quint64 requestId, int matched, bool cancelled, bool truncated,
                           qint64 elapsedMs);
    void recursiveFailed(quint64 requestId, const QString &error);

    void duplicateProgress(quint64 requestId, int scannedFiles, int candidateFiles,
                           const QString &currentPath);
    void duplicateFinished(quint64 requestId,
                           const QVector<miaolan::domain::DuplicateGroup> &groups, int scannedFiles,
                           bool cancelled, qint64 elapsedMs);
    void duplicateFailed(quint64 requestId, const QString &error);

private:
    services::RecursiveFinder *m_recursive = nullptr;
    services::DuplicateFinder *m_duplicate = nullptr;
};

} // namespace commands
} // namespace miaolan
