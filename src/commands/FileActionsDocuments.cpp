#include "commands/FileActions.h"

#include "services/operations/DocumentTemplate.h"
#include "services/operations/OperationEngine.h"

namespace miaolan {
namespace commands {
namespace {

services::DocumentKind toServiceKind(FileActions::NewDocKind kind)
{
    switch (kind) {
    case FileActions::NewDocKind::Text:
        return services::DocumentKind::Text;
    case FileActions::NewDocKind::Markdown:
        return services::DocumentKind::Markdown;
    case FileActions::NewDocKind::Word:
        return services::DocumentKind::Word;
    case FileActions::NewDocKind::Excel:
        return services::DocumentKind::Excel;
    case FileActions::NewDocKind::PowerPoint:
        return services::DocumentKind::PowerPoint;
    }
    return services::DocumentKind::Text;
}

} // namespace

void FileActions::createDocument(const QString &parentDir, const QString &name, NewDocKind kind)
{
    if (m_engine) {
        const services::DocumentKind serviceKind = toServiceKind(kind);
        m_engine->createFile(parentDir, name, services::DocumentTemplate::content(serviceKind));
    }
}

QString FileActions::documentExtension(NewDocKind kind)
{
    return services::DocumentTemplate::extension(toServiceKind(kind));
}

QString FileActions::documentDefaultName(NewDocKind kind)
{
    return services::DocumentTemplate::defaultBaseName(toServiceKind(kind));
}

} // namespace commands
} // namespace miaolan
