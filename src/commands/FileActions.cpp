#include "commands/FileActions.h"

#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "infra/PathUtils.h"
#include "platform/linux/DesktopLauncher.h"
#include "services/filesystem/EntryInspector.h"
#include "services/operations/OperationEngine.h"
#include "services/rename/RenamePlan.h"

#include <QByteArray>
#include <QClipboard>
#include <QDate>
#include <QGuiApplication>
#include <QMimeData>
#include <QUrl>

namespace miaolan {
namespace commands {

FileActions::FileActions(services::OperationEngine *engine, WorkspaceController *workspace,
                         QObject *parent)
    : QObject(parent), m_engine(engine), m_workspace(workspace)
{
    if (!m_engine) {
        return;
    }
    connect(m_engine, &services::OperationEngine::taskStarted, this, &FileActions::taskStarted);
    connect(m_engine, &services::OperationEngine::progressChanged, this,
            &FileActions::progressChanged);
    connect(m_engine, &services::OperationEngine::pausedChanged, this,
            &FileActions::pausedChanged);
    connect(m_engine, &services::OperationEngine::conflictDetected, this,
            &FileActions::conflictDetected);
    connect(m_engine, &services::OperationEngine::taskFinished, this,
            &FileActions::taskFinished);
    connect(m_engine, &services::OperationEngine::queueChanged, this,
            &FileActions::queueChanged);
    connect(m_engine, &services::OperationEngine::undoStateChanged, this,
            &FileActions::undoStateChanged);
    connect(m_engine, &services::OperationEngine::historyChanged, this,
            &FileActions::historyChanged);
}

QStringList FileActions::cleaned(const QStringList &paths) const
{
    QStringList result;
    for (const QString &raw : paths) {
        const QString value = path::clean(raw);
        if (!value.isEmpty() && !result.contains(value)) {
            result.append(value);
        }
    }
    return result;
}

void FileActions::copySelection()
{
    if (!m_workspace) {
        return;
    }
    PaneController *pane = m_workspace->pane(m_workspace->activePane());
    if (pane) {
        copyPaths(pane->selectedPaths());
    }
}

void FileActions::cutSelection()
{
    if (!m_workspace) {
        return;
    }
    PaneController *pane = m_workspace->pane(m_workspace->activePane());
    if (pane) {
        cutPaths(pane->selectedPaths());
    }
}

void FileActions::copyPaths(const QStringList &paths)
{
    const QStringList values = cleaned(paths);
    if (values.isEmpty()) {
        return;
    }
    setClipboard(values, false);
}

void FileActions::cutPaths(const QStringList &paths)
{
    const QStringList values = cleaned(paths);
    if (values.isEmpty()) {
        return;
    }
    setClipboard(values, true);
}

void FileActions::setClipboard(const QStringList &paths, bool cut)
{
    m_paths = paths;
    m_cut = cut;
    syncSystemClipboard();
    emit clipboardChanged();
}

void FileActions::clearClipboard()
{
    if (m_paths.isEmpty() && !m_cut) {
        return;
    }
    m_paths.clear();
    m_cut = false;
    emit clipboardChanged();
}

void FileActions::syncSystemClipboard()
{
    if (!qApp) {
        return;
    }
    QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard) {
        return;
    }
    QList<QUrl> urls;
    QByteArray gnomeData = m_cut ? QByteArray("cut\n") : QByteArray("copy\n");
    for (const QString &item : m_paths) {
        const QUrl url = QUrl::fromLocalFile(item);
        urls.append(url);
        gnomeData.append(url.toEncoded());
        gnomeData.append('\n');
    }
    auto *mime = new QMimeData();
    mime->setUrls(urls);
    mime->setData(QStringLiteral("x-special/gnome-copied-files"), gnomeData);
    clipboard->setMimeData(mime);
}

QStringList FileActions::externalClipboardPaths(bool *cut) const
{
    if (cut) {
        *cut = false;
    }
    if (!qApp) {
        return QStringList();
    }
    const QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard) {
        return QStringList();
    }
    const QMimeData *mime = clipboard->mimeData();
    if (!mime) {
        return QStringList();
    }
    if (cut && mime->hasFormat(QStringLiteral("x-special/gnome-copied-files"))) {
        const QByteArray data = mime->data(QStringLiteral("x-special/gnome-copied-files"));
        *cut = data.startsWith("cut");
    }
    QStringList result;
    const QList<QUrl> urls = mime->urls();
    for (const QUrl &url : urls) {
        if (url.isLocalFile()) {
            const QString local = path::clean(url.toLocalFile());
            if (!local.isEmpty() && !result.contains(local)) {
                result.append(local);
            }
        }
    }
    return result;
}

void FileActions::pasteInto(const QString &destDir)
{
    if (!m_engine) {
        return;
    }
    const QString targetDir = path::clean(destDir);
    if (targetDir.isEmpty()) {
        return;
    }
    if (!m_paths.isEmpty()) {
        if (m_cut) {
            m_engine->move(m_paths, targetDir);
            clearClipboard();
        } else {
            m_engine->copy(m_paths, targetDir);
        }
        return;
    }
    bool externalCut = false;
    const QStringList external = externalClipboardPaths(&externalCut);
    if (external.isEmpty()) {
        return;
    }
    if (externalCut) {
        m_engine->move(external, targetDir);
    } else {
        m_engine->copy(external, targetDir);
    }
}

bool FileActions::dropPaths(const QStringList &paths, const QString &destDir, bool copy)
{
    if (!m_engine) {
        return false;
    }
    const QStringList values = cleaned(paths);
    const QString targetDir = path::clean(destDir);
    if (values.isEmpty() || targetDir.isEmpty()) {
        return false;
    }
    if (copy) {
        m_engine->copy(values, targetDir);
    } else {
        m_engine->move(values, targetDir);
    }
    return true;
}

void FileActions::renamePath(const QString &path, const QString &newName)
{
    if (m_engine) {
        m_engine->renameEntry(path, newName);
    }
}

void FileActions::trashPaths(const QStringList &paths)
{
    if (m_engine) {
        m_engine->trash(cleaned(paths));
    }
}

void FileActions::deletePaths(const QStringList &paths)
{
    if (m_engine) {
        m_engine->removePermanently(cleaned(paths));
    }
}

void FileActions::createFolder(const QString &parentDir, const QString &name)
{
    if (m_engine) {
        m_engine->createFolder(parentDir, name);
    }
}

void FileActions::createFile(const QString &parentDir, const QString &name,
                             const QByteArray &content)
{
    if (m_engine) {
        m_engine->createFile(parentDir, name, content);
    }
}

domain::RenamePlan FileActions::previewBatchRename(const QStringList &names,
                                                   const QStringList &existingNames,
                                                   const domain::RenameRule &rule) const
{
    return services::buildRenamePlan(names, existingNames, rule,
                                     QDate::currentDate().toString(QStringLiteral("yyyyMMdd")));
}

void FileActions::batchRename(const QStringList &paths, const QStringList &newNames)
{
    if (m_engine) {
        m_engine->batchRename(paths, newNames);
    }
}

bool FileActions::openPath(const QString &path, QString *error) const
{
    if (isArchivePseudoPath(path)) {
        if (error) {
            *error = QStringLiteral("压缩包内项目为只读，请先解压后再打开");
        }
        return false;
    }
    return platform::DesktopLauncher::openDefault(path, error);
}

QList<FileActions::AppChoice> FileActions::applications() const
{
    QList<AppChoice> result;
    const QList<platform::DesktopApp> apps = platform::DesktopLauncher::applications();
    for (const platform::DesktopApp &app : apps) {
        AppChoice choice;
        choice.name = app.name;
        choice.exec = app.exec;
        choice.icon = app.icon;
        choice.desktopId = app.desktopId;
        result.append(choice);
    }
    return result;
}

bool FileActions::openWith(const QString &path, const QString &exec, QString *error) const
{
    if (isArchivePseudoPath(path)) {
        if (error) {
            *error = QStringLiteral("压缩包内项目为只读，请先解压后再打开");
        }
        return false;
    }
    const QList<platform::DesktopApp> apps = platform::DesktopLauncher::applications();
    for (const platform::DesktopApp &app : apps) {
        if (app.exec == exec) {
            return platform::DesktopLauncher::launch(app, path, error);
        }
    }
    if (error) {
        *error = QStringLiteral("未找到所选应用");
    }
    return false;
}

domain::EntryProperties FileActions::inspect(const QString &path)
{
    if (isArchivePseudoPath(path)) {
        domain::EntryProperties props;
        props.path = path::clean(path);
        props.name = path::displayName(props.path);
        props.error = QStringLiteral("压缩包内项目为只读，暂不支持查看属性");
        return props;
    }
    return services::EntryInspector::inspect(path);
}

bool FileActions::isBusy() const
{
    return m_engine && m_engine->isBusy();
}

quint64 FileActions::activeTaskId() const
{
    return m_engine ? m_engine->activeTaskId() : 0;
}

QList<domain::OperationTaskInfo> FileActions::taskQueue() const
{
    return m_engine ? m_engine->tasks() : QList<domain::OperationTaskInfo>();
}

bool FileActions::canUndo() const
{
    return m_engine && m_engine->canUndo();
}

QString FileActions::undoDescription() const
{
    return m_engine ? m_engine->undoDescription() : QString();
}

void FileActions::undo()
{
    if (m_engine) {
        m_engine->undo();
    }
}

void FileActions::pauseTask(quint64 taskId)
{
    if (m_engine) {
        m_engine->pause(taskId);
    }
}

void FileActions::resumeTask(quint64 taskId)
{
    if (m_engine) {
        m_engine->resume(taskId);
    }
}

void FileActions::cancelTask(quint64 taskId)
{
    if (m_engine) {
        m_engine->cancel(taskId);
    }
}

void FileActions::resolveConflict(quint64 taskId, domain::ConflictChoice choice,
                                  bool applyToAll)
{
    if (m_engine) {
        m_engine->resolveConflict(taskId, choice, applyToAll);
    }
}

} // namespace commands
} // namespace miaolan
