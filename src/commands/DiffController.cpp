#include "commands/DiffController.h"

#include "services/diff/TextDiff.h"

namespace miaolan {
namespace commands {

DiffController::DiffController(QObject *parent) : QObject(parent)
{
}

bool DiffController::loadLines(const QString &path, QStringList *lines, QString *error) const
{
    return services::readTextLines(path, lines, error);
}

} // namespace commands
} // namespace miaolan
