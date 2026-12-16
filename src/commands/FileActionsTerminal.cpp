#include "commands/FileActions.h"

#include "platform/linux/TerminalLauncher.h"

namespace miaolan {
namespace commands {

bool FileActions::openTerminal(const QString &directory, QString *error)
{
    return platform::TerminalLauncher::open(directory, error);
}

} // namespace commands
} // namespace miaolan
