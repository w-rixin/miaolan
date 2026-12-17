#include "services/operations/OperationEngine.h"

#include "services/filesystem/ArchiveEditor.h"

#include <QMutexLocker>

namespace miaolan {
namespace services {
namespace {

bool waitPausedForArchive(EngineControl &control)
{
    if (control.pause.load()) {
        QMutexLocker locker(&control.mutex);
        while (control.pause.load() && !control.cancel.load()) {
            control.condition.wait(&control.mutex, 100);
        }
    }
    return control.cancel.load();
}

} // namespace

void OperationEngine::runArchiveEdit(const OperationTask &task, EngineControl &control,
                                     TaskOutcome &outcome)
{
    if (task.archivePlan.archiveFile.isEmpty() || task.archivePlan.actions.isEmpty()) {
        outcome.error = QStringLiteral("没有可应用的编辑操作");
        return;
    }
    if (waitPausedForArchive(control)) {
        outcome.cancelled = true;
        outcome.error = QStringLiteral("已取消");
        return;
    }
    const quint64 taskId = control.taskId;
    const auto cancelled = [&control]() { return control.cancel.load(); };
    const auto progress = [this, &control, taskId](qint64 done, qint64 total,
                                                    const QString &file) {
        if (waitPausedForArchive(control)) {
            return;
        }
        emit progressChanged(taskId, done, total, file);
    };
    QString error;
    const bool ok = ArchiveEditor::edit(task.archivePlan, progress, cancelled, &error);
    if (!ok) {
        if (control.cancel.load()) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
        } else {
            outcome.error = error.isEmpty() ? QStringLiteral("编辑压缩包失败") : error;
        }
        return;
    }
    outcome.success = true;
}

} // namespace services
} // namespace miaolan
