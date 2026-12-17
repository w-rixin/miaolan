#pragma once

#include "domain/FileOperation.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QQueue>
#include <QStringList>
#include <QWaitCondition>

#include <atomic>
#include <memory>

class QThreadPool;

namespace miaolan {
namespace services {

// 可撤销记录：kind 描述原操作，from/to/trashInfo 保存反向操作所需信息。
struct UndoRecord {
    domain::OpKind kind = domain::OpKind::Copy;
    QStringList from;
    QStringList to;
    QStringList trashInfo;
    QString description;
};

// 一个队列任务：复制/移动的 destination 是目标目录；Rename 的 destination 是原路径、
// newName 是新名称；NewFolder/NewFile 的 destination 是父目录；Undo 使用 undoRecord。
struct OperationTask {
    quint64 id = 0;
    domain::OpKind kind = domain::OpKind::Copy;
    QStringList sources;
    QString destination;
    QString newName;
    QStringList newNames; // BatchRename：与 sources 一一对应的新名称
    QByteArray newContent; // NewFile：新文件的初始内容（空表示空白文件）
    domain::ArchiveEditPlan archivePlan; // ArchiveEdit：编辑计划
    UndoRecord undoRecord;
    // 目标已存在时的预设处理策略；Ask 表示交给 UI 弹窗决定（同步等批量场景可预设为 Overwrite）。
    domain::ConflictChoice conflictPolicy = domain::ConflictChoice::Ask;
};

struct TaskOutcome {
    bool success = false;
    bool cancelled = false;
    bool hasUndo = false;
    QString error;
    UndoRecord undo;
};

// 任务控制块（主线程与工作线程共享）：暂停/取消标志与冲突等待条件变量。
struct EngineControl {
    QMutex mutex;
    QWaitCondition condition;
    std::atomic_bool cancel{false};
    std::atomic_bool pause{false};
    bool conflictPending = false;
    bool applyToAll = false;
    domain::ConflictChoice conflictChoice = domain::ConflictChoice::Skip;
    domain::ConflictChoice allChoice = domain::ConflictChoice::Skip;
    quint64 taskId = 0;
};

// 后台文件操作引擎：FIFO 队列、单工作线程、进度/暂停/取消、冲突询问（阻塞等待 UI 决定）、
// 会话内撤销栈（最多 50 条）。所有公有方法都在主线程调用；信号可能从工作线程发出。
class OperationEngine : public QObject
{
    Q_OBJECT

public:
    explicit OperationEngine(QObject *parent = nullptr);
    ~OperationEngine() override;

    quint64 copy(const QStringList &sources, const QString &destDir);
    quint64 copy(const QStringList &sources, const QString &destDir,
                 domain::ConflictChoice conflictPolicy);
    quint64 move(const QStringList &sources, const QString &destDir);
    quint64 renameEntry(const QString &sourcePath, const QString &newName);
    quint64 trash(const QStringList &paths);
    quint64 removePermanently(const QStringList &paths);
    quint64 createFolder(const QString &parentDir, const QString &name);
    quint64 createFile(const QString &parentDir, const QString &name,
                       const QByteArray &content = QByteArray());
    quint64 batchRename(const QStringList &sources, const QStringList &newNames);
    // 解压压缩包（archivePath 可为本地路径或压缩包伪路径）；subfolderName 非空时解压到 destDir 下该子目录。
    quint64 extractArchive(const QString &archivePath, const QString &destDir,
                           const QString &subfolderName = QString());
    // 压缩包原地编辑事务（解压→编辑→重打包→原子替换）。
    quint64 archiveEdit(const domain::ArchiveEditPlan &plan);

    bool canUndo() const { return !m_undoStack.isEmpty(); }
    QString undoDescription() const;
    quint64 undo();

    bool isBusy() const { return m_activeId != 0; }
    int pendingCount() const { return m_queue.size() + (m_activeId != 0 ? 1 : 0); }
    quint64 activeTaskId() const { return m_activeId; }
    // 当前队列快照：首项为运行中任务（如有），其后按 FIFO 顺序列出等待中任务。
    QList<domain::OperationTaskInfo> tasks() const;
    // 操作历史（最近 100 条，新的在前）。
    QList<domain::OperationRecord> history() const;
    quint64 retry(int index);
    void clearHistory();

    void pause(quint64 taskId);
    void resume(quint64 taskId);
    void cancel(quint64 taskId);
    void cancelAll();
    void resolveConflict(quint64 taskId, domain::ConflictChoice choice, bool applyToAll);

    static QString describeTask(const OperationTask &task);

signals:
    void taskStarted(quint64 taskId, const QString &description);
    void progressChanged(quint64 taskId, qint64 doneBytes, qint64 totalBytes,
                         const QString &currentFile);
    void pausedChanged(quint64 taskId, bool paused);
    void conflictDetected(quint64 taskId, const QString &sourcePath, const QString &targetPath);
    void taskFinished(quint64 taskId, bool success, bool cancelled, const QString &error);
    void queueChanged();
    void undoStateChanged();
    void historyChanged();

private:
    static QString taskDescription(const OperationTask &task, bool active);
    quint64 enqueue(const OperationTask &task);
    void startNext();
    void onTaskFinished(quint64 taskId, const TaskOutcome &outcome);
    // 记录操作历史（OperationEngineHistory.cpp）。
    void recordHistory(quint64 taskId, const TaskOutcome &outcome);

    // 工作线程执行体（OperationWorker.cpp）。
    TaskOutcome executeTask(const OperationTask &task, EngineControl &control);
    domain::ConflictChoice askConflict(EngineControl &control, quint64 taskId,
                                       const QString &sourcePath, const QString &targetPath);
    void runTransfer(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);
    void runRename(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);
    void runTrash(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);
    void runDeleteForever(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);
    void runCreate(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);
    void runBatchRename(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);
    void runExtract(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);
    void runArchiveEdit(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);
    void undoBatchRename(const UndoRecord &record, EngineControl &control, TaskOutcome &outcome);
    void runUndo(const OperationTask &task, EngineControl &control, TaskOutcome &outcome);

    QThreadPool *m_pool = nullptr;
    QHash<quint64, OperationTask> m_tasks;
    QHash<quint64, std::shared_ptr<EngineControl>> m_controls;
    QQueue<quint64> m_queue;
    QList<UndoRecord> m_undoStack;
    QList<domain::OperationRecord> m_history;
    // 重试记录所需的原始任务参数（按 taskId 索引，完成后保留至历史淘汰）。
    QHash<quint64, OperationTask> m_retryTasks;
    QList<quint64> m_retryOrder;
    quint64 m_nextId = 0;
    quint64 m_activeId = 0;
    QString m_activeDescription;
    std::shared_ptr<std::atomic_bool> m_alive;
};

} // namespace services
} // namespace miaolan
