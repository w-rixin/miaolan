#include "services/operations/OperationEngine.h"

#include <QDateTime>

namespace miaolan {
namespace services {

void OperationEngine::recordHistory(quint64 taskId, const TaskOutcome &outcome)
{
    domain::OperationRecord record;
    record.id = taskId;
    record.time = QDateTime::currentDateTime().toString(QStringLiteral("MM-dd hh:mm:ss"));
    record.success = outcome.success;
    record.cancelled = outcome.cancelled;
    record.error = outcome.error;
    const auto retryIt = m_retryTasks.constFind(taskId);
    if (retryIt != m_retryTasks.constEnd()) {
        const OperationTask &task = retryIt.value();
        record.description = taskDescription(task, false);
        record.kind = task.kind;
        record.sources = task.sources;
        record.destination = task.destination;
        record.newName = task.newName;
        record.newNames = task.newNames;
    } else {
        // Undo 类型未保留参数，统一记为「撤销操作」，不可重试。
        record.description = QStringLiteral("撤销操作");
        record.kind = domain::OpKind::Undo;
    }
    m_history.prepend(record);
    while (m_history.size() > 100) {
        m_history.removeLast();
    }
    emit historyChanged();
}

QList<domain::OperationRecord> OperationEngine::history() const
{
    return m_history;
}

void OperationEngine::clearHistory()
{
    m_history.clear();
    m_retryTasks.clear();
    m_retryOrder.clear();
    emit historyChanged();
}

quint64 OperationEngine::retry(int index)
{
    if (index < 0 || index >= m_history.size()) {
        return 0;
    }
    const domain::OperationRecord &record = m_history.at(index);
    const auto retryIt = m_retryTasks.constFind(record.id);
    if (retryIt == m_retryTasks.constEnd()) {
        return 0; // 撤销记录或无原始参数，不支持重试
    }
    const OperationTask original = retryIt.value();
    OperationTask task;
    task.kind = original.kind;
    task.sources = original.sources;
    task.destination = original.destination;
    task.newName = original.newName;
    task.newNames = original.newNames;
    task.newContent = original.newContent;
    task.archivePlan = original.archivePlan;
    task.conflictPolicy = domain::ConflictChoice::Ask;
    switch (original.kind) {
    case domain::OpKind::Copy:
    case domain::OpKind::Move:
    case domain::OpKind::Trash:
    case domain::OpKind::DeleteForever:
    case domain::OpKind::NewFolder:
    case domain::OpKind::NewFile:
    case domain::OpKind::BatchRename:
    case domain::OpKind::Rename:
    case domain::OpKind::ExtractArchive:
    case domain::OpKind::ArchiveEdit:
        break;
    case domain::OpKind::Undo:
        return 0;
    }
    return enqueue(task);
}

} // namespace services
} // namespace miaolan
