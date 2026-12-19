#include "commands/TrashController.h"

#include "platform/linux/Trash.h"

namespace miaolan {
namespace commands {

TrashController::TrashController(QObject *parent) : QObject(parent)
{
}

QVector<domain::TrashEntry> TrashController::list() const
{
    const QVector<platform::TrashItem> items = platform::Trash::listItems();
    QVector<domain::TrashEntry> entries;
    entries.reserve(items.size());
    for (const platform::TrashItem &item : items) {
        domain::TrashEntry entry;
        entry.infoPath = item.infoPath;
        entry.name = item.name;
        entry.originalPath = item.originalPath;
        entry.deletionDate = item.deletionDate;
        entries.append(entry);
    }
    return entries;
}

bool TrashController::restore(const QString &infoPath, QString *error)
{
    QString restored;
    return platform::Trash::restore(infoPath, &restored, error);
}

bool TrashController::permanentDelete(const QString &infoPath, QString *error)
{
    return platform::Trash::permanentDelete(infoPath, error);
}

int TrashController::empty(QString *error)
{
    return platform::Trash::empty(error);
}

} // namespace commands
} // namespace miaolan
