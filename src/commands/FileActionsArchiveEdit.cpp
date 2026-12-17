#include "commands/FileActions.h"

#include "services/filesystem/ArchiveNavigator.h"
#include "services/operations/DocumentTemplate.h"
#include "services/operations/OperationEngine.h"

namespace miaolan {
namespace commands {
namespace {

// 由包内条目的伪路径拆出压缩包文件与包内相对路径。
bool entryParts(const QString &pseudoPath, QString *archiveFile, QString *inner)
{
    return services::ArchiveNavigator::parsePath(pseudoPath, archiveFile, inner);
}

} // namespace

quint64 FileActions::archiveCreateFolder(const QString &pseudoDir, const QString &name)
{
    if (!m_engine) {
        return 0;
    }
    QString archiveFile;
    QString inner;
    if (!entryParts(pseudoDir, &archiveFile, &inner)) {
        return 0;
    }
    domain::ArchiveEditPlan plan;
    plan.archiveFile = archiveFile;
    domain::ArchiveEditAction action;
    action.kind = domain::ArchiveEditKind::CreateFolder;
    action.path = inner;
    action.name = name.trimmed();
    plan.actions.append(action);
    return m_engine->archiveEdit(plan);
}

quint64 FileActions::archiveCreateFile(const QString &pseudoDir, const QString &name,
                                       const QByteArray &content)
{
    if (!m_engine) {
        return 0;
    }
    QString archiveFile;
    QString inner;
    if (!entryParts(pseudoDir, &archiveFile, &inner)) {
        return 0;
    }
    domain::ArchiveEditPlan plan;
    plan.archiveFile = archiveFile;
    domain::ArchiveEditAction action;
    action.kind = domain::ArchiveEditKind::CreateFile;
    action.path = inner;
    action.name = name.trimmed();
    action.content = content;
    plan.actions.append(action);
    return m_engine->archiveEdit(plan);
}

quint64 FileActions::archiveRename(const QString &pseudoPath, const QString &newName)
{
    if (!m_engine) {
        return 0;
    }
    QString archiveFile;
    QString inner;
    if (!entryParts(pseudoPath, &archiveFile, &inner)) {
        return 0;
    }
    domain::ArchiveEditPlan plan;
    plan.archiveFile = archiveFile;
    domain::ArchiveEditAction action;
    action.kind = domain::ArchiveEditKind::Rename;
    action.path = inner;
    action.name = newName.trimmed();
    plan.actions.append(action);
    return m_engine->archiveEdit(plan);
}

quint64 FileActions::archiveRemove(const QStringList &pseudoPaths)
{
    if (!m_engine || pseudoPaths.isEmpty()) {
        return 0;
    }
    QString archiveFile;
    QString firstInner;
    if (!entryParts(pseudoPaths.first(), &archiveFile, &firstInner)) {
        return 0;
    }
    domain::ArchiveEditPlan plan;
    plan.archiveFile = archiveFile;
    for (const QString &item : pseudoPaths) {
        QString itemArchive;
        QString inner;
        if (!entryParts(item, &itemArchive, &inner) || itemArchive != archiveFile) {
            continue;
        }
        domain::ArchiveEditAction action;
        action.kind = domain::ArchiveEditKind::Remove;
        action.path = inner;
        plan.actions.append(action);
    }
    return m_engine->archiveEdit(plan);
}

namespace {

services::DocumentKind toDocumentKind(FileActions::NewDocKind kind)
{
    switch (kind) {
    case FileActions::NewDocKind::Markdown:
        return services::DocumentKind::Markdown;
    case FileActions::NewDocKind::Word:
        return services::DocumentKind::Word;
    case FileActions::NewDocKind::Excel:
        return services::DocumentKind::Excel;
    case FileActions::NewDocKind::PowerPoint:
        return services::DocumentKind::PowerPoint;
    case FileActions::NewDocKind::Text:
        break;
    }
    return services::DocumentKind::Text;
}

} // namespace

quint64 FileActions::archiveCreateDocument(const QString &pseudoDir, const QString &name,
                                           NewDocKind kind)
{
    return archiveCreateFile(pseudoDir, name, services::DocumentTemplate::content(toDocumentKind(kind)));
}

quint64 FileActions::archiveImportClipboard(const QString &pseudoDir)
{
    QStringList sources = m_paths;
    if (sources.isEmpty()) {
        bool externalCut = false;
        sources = externalClipboardPaths(&externalCut);
    }
    return archiveImport(sources, pseudoDir);
}

quint64 FileActions::archiveImport(const QStringList &localPaths, const QString &pseudoDir)
{
    if (!m_engine || localPaths.isEmpty()) {
        return 0;
    }
    QString archiveFile;
    QString inner;
    if (!entryParts(pseudoDir, &archiveFile, &inner)) {
        return 0;
    }
    domain::ArchiveEditPlan plan;
    plan.archiveFile = archiveFile;
    for (const QString &source : localPaths) {
        domain::ArchiveEditAction action;
        action.kind = domain::ArchiveEditKind::Import;
        action.path = inner;
        action.source = source;
        plan.actions.append(action);
    }
    return m_engine->archiveEdit(plan);
}

} // namespace commands
} // namespace miaolan
