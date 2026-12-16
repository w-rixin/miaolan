#include "platform/linux/TerminalLauncher.h"

#include <QProcess>
#include <QStandardPaths>
#include <QStringList>

namespace miaolan {
namespace platform {

namespace {

QStringList candidatePrograms()
{
    return QStringList{QStringLiteral("x-terminal-emulator"), QStringLiteral("qterminal"),
                       QStringLiteral("gnome-terminal"),      QStringLiteral("mate-terminal"),
                       QStringLiteral("konsole"),             QStringLiteral("xfce4-terminal"),
                       QStringLiteral("lxterminal"),          QStringLiteral("xterm")};
}

// 已知终端的工作目录参数（部分终端经 D-Bus 复用已有进程时会忽略子进程 cwd，需显式传参）。
QStringList argumentsFor(const QString &program, const QString &directory)
{
    const QString base = program.section(QLatin1Char('/'), -1);
    if (base == QStringLiteral("gnome-terminal") || base == QStringLiteral("mate-terminal")
        || base == QStringLiteral("xfce4-terminal") || base == QStringLiteral("lxterminal")) {
        return QStringList{QStringLiteral("--working-directory=%1").arg(directory)};
    }
    if (base == QStringLiteral("konsole")) {
        return QStringList{QStringLiteral("--workdir"), directory};
    }
    // 其余终端（x-terminal-emulator 转发、qterminal、xterm）直接继承启动进程的工作目录。
    return QStringList();
}

} // namespace

QString TerminalLauncher::terminalProgram()
{
    for (const QString &name : candidatePrograms()) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return QString();
}

bool TerminalLauncher::open(const QString &directory, QString *error)
{
    const QString target = directory.isEmpty() ? QStringLiteral("/") : directory;
    const QString program = terminalProgram();
    if (program.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未找到可用的终端程序（x-terminal-emulator、qterminal、"
                                    "gnome-terminal、xterm 等均不可用）。");
        }
        return false;
    }
    if (!QProcess::startDetached(program, argumentsFor(program, target), target)) {
        if (error) {
            *error = QStringLiteral("无法启动终端：%1").arg(program);
        }
        return false;
    }
    return true;
}

} // namespace platform
} // namespace miaolan
