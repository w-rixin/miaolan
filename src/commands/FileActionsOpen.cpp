#include "commands/FileActions.h"

#include "platform/linux/DesktopLauncher.h"

namespace miaolan {
namespace commands {

QList<FileActions::AppChoice> FileActions::applicationsFor(const QString &path) const
{
    QList<AppChoice> result;
    const QList<platform::DesktopApp> apps = platform::DesktopLauncher::applicationsFor(path);
    for (const platform::DesktopApp &app : apps) {
        AppChoice choice;
        choice.name = app.name;
        choice.exec = app.exec;
        choice.icon = app.icon;
        choice.desktopId = app.desktopId;
        choice.note = app.note;
        result.append(choice);
    }
    return result;
}

} // namespace commands
} // namespace miaolan
