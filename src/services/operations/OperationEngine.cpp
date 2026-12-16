#include "services/operations/OperationEngine.h"

#include "infra/PathUtils.h"
#include "infra/Runnable.h"
#include "services/filesystem/ArchiveNavigator.h"
#include "services/operations/FileOps.h"

#include <QMetaObject>
#include <QThreadPool>

namespace miaolan {
namespace services {
namespace {

QStringList cleanedPaths(const QStringList &paths)
{
    QStringList result;
    result.reserve(paths.size());
    for (const QString &raw : paths) {
        const QString cleaned = path::clean(raw);
        if (!cleaned.isEmpty() && !result.contains(cleaned)) {
            result.append(cleaned);
        }
    }
    return result;
}

} // namespace

OperationEngine::OperationEngine(QObject *parent)
    : QObject(parent), m_alive(std::make_shared<std::atomic_bool>(true))
{
    m_pool = new QThreadPool(this);
    m_pool->setMaxThreadCount(1);
}

OperationEngine::~OperationEngine()
{
    m_alive->store(false);
    cancelAll();
    m_pool->waitForDone();
}

quint64 OperationEngine::enqueue(const OperationTask &rawTask)
{
    OperationTask task = rawTask;
    task.id = ++m_nextId;
    m_tasks.insert(task.id, task);
    m_queue.enqueue(task.id);
    startNext();
    return task.id;
}

quint64 OperationEngine::copy(const QStringList &sources, const QString &destDir)
{
    return copy(sources, destDir, domain::ConflictChoice::Ask);
}

quint64 OperationEngine::copy(const QStringList &sources, const QString &destDir,
                              domain::ConflictChoice conflictPolicy)
{
    OperationTask task;
    task.kind = domain::OpKind::Copy;
    task.sources = cleanedPaths(sources);
    task.destination = path::clean(destDir);
    task.conflictPolicy =
        domain::isResolvedChoice(conflictPolicy) ? conflictPolicy : domain::ConflictChoice::Ask;
    return enqueue(task);
}

quint64 OperationEngine::move(const QStringList &sources, const QString &destDir)
{
    OperationTask task;
    task.kind = domain::OpKind::Move;
    task.sources = cleanedPaths(sources);
    task.destination = path::clean(destDir);
    return enqueue(task);
}

quint64 OperationEngine::renameEntry(const QString &sourcePath, const QString &newName)
{
    OperationTask task;
    task.kind = domain::OpKind::Rename;
    task.sources = cleanedPaths(QStringList{sourcePath});
    task.newName = newName.trimmed();
    return enqueue(task);
}

quint64 OperationEngine::trash(const QStringList &paths)
{
    OperationTask task;
    task.kind = domain::OpKind::Trash;
    task.sources = cleanedPaths(paths);
    return enqueue(task);
}

quint64 OperationEngine::removePermanently(const QStringList &paths)
{
    OperationTask task;
    task.kind = domain::OpKind::DeleteForever;
    task.sources = cleanedPaths(paths);
    return enqueue(task);
}

quint64 OperationEngine::createFolder(const QString &parentDir, const QString &name)
{
    OperationTask task;
    task.kind = domain::OpKind::NewFolder;
    task.destination = path::clean(parentDir);
    task.newName = name.trimmed();
    return enqueue(task);
}

quint64 OperationEngine::createFile(const QString &parentDir, const QString &name)
{
    OperationTask task;
    task.kind = domain::OpKind::NewFile;
    task.destination = path::clean(parentDir);
    task.newName = name.trimmed();
    return enqueue(task);
}

quint64 OperationEngine::batchRename(const QStringList &sources, const QStringList &newNames)
{
    const QStringList cleaned = cleanedPaths(sources);
    if (cleaned.isEmpty() || cleaned.size() != newNames.size()) {
        return 0;
    }
    OperationTask task;
    task.kind = domain::OpKind::BatchRename;
    task.sources = cleaned;
    for (const QString &name : newNames) {
        task.newNames.append(name.trimmed());
    }
    return enqueue(task);
}

quint64 OperationEngine::extractArchive(const QString &archivePath, const QString &destDir,
                                        const QString &subfolderName)
{
    QString archiveFile = path::clean(archivePath);
    if (ArchiveNavigator::isArchivePath(archivePath)) {
        QString inner;
        if (!ArchiveNavigator::parsePath(archivePath, &archiveFile, &inner)) {
            return 0;
        }
    }
    const QString destination = path::clean(destDir);
    if (archiveFile.isEmpty() || destination.isEmpty()) {
        return 0;
    }
    OperationTask task;
    task.kind = domain::OpKind::ExtractArchive;
    task.sources = QStringList{archiveFile};
    task.destination = destination;
    task.newName = subfolderName.trimmed();
    return enqueue(task);
}

QString OperationEngine::undoDescription() const
{
    return m_undoStack.isEmpty() ? QString() : m_undoStack.last().description;
}

quint64 OperationEngine::undo()
{
    if (m_undoStack.isEmpty()) {
        return 0;
    }
    OperationTask task;
    task.kind = domain::OpKind::Undo;
    task.undoRecord = m_undoStack.takeLast();
    emit undoStateChanged();
    return enqueue(task);
}

void OperationEngine::pause(quint64 taskId)
{
    const std::shared_ptr<EngineControl> control = m_controls.value(taskId);
    if (!control || control->cancel.load() || control->pause.load()) {
        return;
    }
    control->pause.store(true);
    emit pausedChanged(taskId, true);
}

void OperationEngine::resume(quint64 taskId)
{
    const std::shared_ptr<EngineControl> control = m_controls.value(taskId);
    if (!control || !control->pause.load()) {
        return;
    }
    control->pause.store(false);
    {
        QMutexLocker locker(&control->mutex);
        control->condition.wakeAll();
    }
    emit pausedChanged(taskId, false);
}

void OperationEngine::cancel(quint64 taskId)
{
    const std::shared_ptr<EngineControl> control = m_controls.value(taskId);
    if (control) {
        control->cancel.store(true);
        {
            QMutexLocker locker(&control->mutex);
            control->condition.wakeAll();
        }
        return;
    }
    if (m_queue.removeOne(taskId)) {
        m_tasks.remove(taskId);
        emit taskFinished(taskId, false, true, QStringLiteral("已取消"));
    }
}

void OperationEngine::cancelAll()
{
    const QList<std::shared_ptr<EngineControl>> controls = m_controls.values();
    for (const std::shared_ptr<EngineControl> &control : controls) {
        control->cancel.store(true);
        QMutexLocker locker(&control->mutex);
        control->condition.wakeAll();
    }
    while (!m_queue.isEmpty()) {
        const quint64 queuedId = m_queue.dequeue();
        m_tasks.remove(queuedId);
        emit taskFinished(queuedId, false, true, QStringLiteral("已取消"));
    }
}

void OperationEngine::resolveConflict(quint64 taskId, domain::ConflictChoice choice,
                                      bool applyToAll)
{
    const std::shared_ptr<EngineControl> control = m_controls.value(taskId);
    if (!control) {
        return;
    }
    QMutexLocker locker(&control->mutex);
    control->conflictChoice = choice;
    if (applyToAll) {
        control->applyToAll = true;
        control->allChoice = choice;
    }
    control->conflictPending = false;
    control->condition.wakeAll();
}

QString OperationEngine::describeTask(const OperationTask &task)
{
    const QString targetName = path::displayName(task.destination);
    switch (task.kind) {
    case domain::OpKind::Copy:
        return QStringLiteral("正在复制 %1 个项目到 %2").arg(task.sources.size()).arg(targetName);
    case domain::OpKind::Move:
        return QStringLiteral("正在移动 %1 个项目到 %2").arg(task.sources.size()).arg(targetName);
    case domain::OpKind::Rename:
        return QStringLiteral("正在重命名 %1 → %2")
            .arg(path::displayName(task.sources.value(0)), task.newName);
    case domain::OpKind::Trash:
        return QStringLiteral("正在删除 %1 个项目到回收站").arg(task.sources.size());
    case domain::OpKind::DeleteForever:
        return QStringLiteral("正在永久删除 %1 个项目").arg(task.sources.size());
    case domain::OpKind::NewFolder:
        return QStringLiteral("正在新建文件夹 %1").arg(task.newName);
    case domain::OpKind::NewFile:
        return QStringLiteral("正在新建文件 %1").arg(task.newName);
    case domain::OpKind::BatchRename:
        return QStringLiteral("正在批量重命名 %1 个项目").arg(task.sources.size());
    case domain::OpKind::ExtractArchive:
        return QStringLiteral("正在解压 %1").arg(path::displayName(task.sources.value(0)));
    case domain::OpKind::Undo:
        return QStringLiteral("正在撤销：%1").arg(task.undoRecord.description);
    }
    return QString();
}

void OperationEngine::startNext()
{
    if (m_activeId != 0 || m_queue.isEmpty()) {
        return;
    }
    const quint64 taskId = m_queue.dequeue();
    const OperationTask task = m_tasks.take(taskId);
    auto control = std::make_shared<EngineControl>();
    control->taskId = taskId;
    m_controls.insert(taskId, control);
    m_activeId = taskId;
    emit taskStarted(taskId, describeTask(task));

    OperationEngine *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    m_pool->start(new infra::FunctionRunnable([self, alive, task, taskId, control]() {
        TaskOutcome outcome = self->executeTask(task, *control);
        if (!alive->load()) {
            return;
        }
        QMetaObject::invokeMethod(
            self, [self, taskId, outcome]() { self->onTaskFinished(taskId, outcome); },
            Qt::QueuedConnection);
    }));
}

void OperationEngine::onTaskFinished(quint64 taskId, const TaskOutcome &outcome)
{
    m_controls.remove(taskId);
    m_activeId = 0;
    if (outcome.undo.kind == domain::OpKind::Undo) {
        emit undoStateChanged();
    } else if (outcome.success && outcome.hasUndo) {
        m_undoStack.append(outcome.undo);
        while (m_undoStack.size() > 50) {
            m_undoStack.removeFirst();
        }
        emit undoStateChanged();
    }
    emit taskFinished(taskId, outcome.success, outcome.cancelled, outcome.error);
    startNext();
}

} // namespace services
} // namespace miaolan
