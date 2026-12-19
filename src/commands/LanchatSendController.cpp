#include "commands/LanchatSendController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace miaolan {
namespace commands {
namespace {

// 从廉勤通生成的 desktop 文件里取真实可执行文件路径。
// 形如：Exec="/opt/lanchat/lanchat" --send-to %F
QString executableFromDesktop(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (!line.startsWith(QStringLiteral("Exec="))) {
            continue;
        }
        QString exec = line.mid(5).trimmed();
        const int marker = exec.indexOf(QStringLiteral(" --send-to"));
        if (marker >= 0) {
            exec = exec.left(marker).trimmed();
        }
        exec.remove(QLatin1Char('"'));
        if (!exec.isEmpty()) {
            return exec;
        }
    }
    return QString();
}

QStringList localPaths(const QStringList &paths)
{
    QStringList result;
    for (const QString &path : paths) {
        const QString trimmed = path.trimmed();
        if (trimmed.isEmpty() || !QFileInfo(trimmed).isAbsolute()) {
            continue;
        }
        result.append(trimmed);
    }
    return result;
}

} // namespace

LanchatSendController::LanchatSendController(QObject *parent) : QObject(parent)
{
}

QString LanchatSendController::executablePath()
{
    const QString home = QDir::homePath();
    const QString fromDesktop = executableFromDesktop(
        home + QStringLiteral("/.local/share/applications/lanchat-send.desktop"));
    if (!fromDesktop.isEmpty() && QFileInfo::exists(fromDesktop)) {
        return fromDesktop;
    }

    const QStringList candidates = {
        QStringLiteral("/usr/bin/lanchat"),
        QStringLiteral("/usr/local/bin/lanchat"),
        QStringLiteral("/opt/lanchat/lanchat"),
    };
    for (const QString &candidate : candidates) {
        if (QFileInfo::exists(candidate)) {
            return candidate;
        }
    }
    return QStandardPaths::findExecutable(QStringLiteral("lanchat"));
}

bool LanchatSendController::sendPaths(const QStringList &paths, QString *error) const
{
    const QStringList usable = localPaths(paths);
    if (usable.isEmpty()) {
        if (error) {
            *error = QStringLiteral("请先选中要发送的本地文件或文件夹");
        }
        return false;
    }
    const QString executable = executablePath();
    if (executable.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未找到廉勤通，请先安装并在设置中开启右键发送");
        }
        return false;
    }

    QStringList arguments;
    arguments.append(QStringLiteral("--send-to"));
    arguments.append(usable);
    if (!QProcess::startDetached(executable, arguments)) {
        if (error) {
            *error = QStringLiteral("启动廉勤通失败：%1").arg(executable);
        }
        return false;
    }
    return true;
}

} // namespace commands
} // namespace miaolan
