#include "platform/linux/DesktopLauncher.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSet>
#include <QTextStream>
#include <QUrl>

#include <algorithm>

namespace miaolan {
namespace platform {
namespace {

bool splitExec(const QString &command, QStringList *tokens)
{
    QString current;
    bool inQuote = false;
    bool hasToken = false;
    for (int index = 0; index < command.size(); ++index) {
        const QChar ch = command.at(index);
        if (ch == QLatin1Char('"')) {
            inQuote = !inQuote;
            hasToken = true;
            continue;
        }
        if (ch == QLatin1Char('\\') && index + 1 < command.size()) {
            current.append(command.at(++index));
            hasToken = true;
            continue;
        }
        if (!inQuote && ch.isSpace()) {
            if (hasToken) {
                tokens->append(current);
                current.clear();
                hasToken = false;
            }
            continue;
        }
        current.append(ch);
        hasToken = true;
    }
    if (inQuote) {
        return false;
    }
    if (hasToken) {
        tokens->append(current);
    }
    return true;
}

bool acceptsFiles(const QString &exec)
{
    return exec.contains(QStringLiteral("%f")) || exec.contains(QStringLiteral("%F"))
           || exec.contains(QStringLiteral("%u")) || exec.contains(QStringLiteral("%U"))
           || !exec.contains(QLatin1Char('%'));
}

DesktopApp parseDesktopFile(const QString &filePath)
{
    DesktopApp app;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return app;
    }
    QTextStream stream(&file);
    stream.setCodec("UTF-8");
    bool inEntry = false;
    bool hidden = false;
    QString type;
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            if (inEntry) {
                break;
            }
            inEntry = line == QStringLiteral("[Desktop Entry]");
            continue;
        }
        if (!inEntry || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const int equals = line.indexOf(QLatin1Char('='));
        if (equals <= 0) {
            continue;
        }
        const QString key = line.left(equals);
        const QString value = line.mid(equals + 1).trimmed();
        if (key == QStringLiteral("Name")) {
            app.name = value;
        } else if (key == QStringLiteral("Exec")) {
            app.exec = value;
        } else if (key == QStringLiteral("Icon")) {
            app.icon = value;
        } else if (key == QStringLiteral("Type")) {
            type = value;
        } else if (key == QStringLiteral("NoDisplay") || key == QStringLiteral("Hidden")) {
            hidden = hidden || value.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0;
        }
    }
    if (hidden || app.name.isEmpty() || app.exec.isEmpty()) {
        return DesktopApp();
    }
    if (!type.isEmpty() && type != QStringLiteral("Application")) {
        return DesktopApp();
    }
    if (!acceptsFiles(app.exec)) {
        return DesktopApp();
    }
    app.desktopId = QFileInfo(filePath).completeBaseName();
    return app;
}

} // namespace

bool DesktopLauncher::openDefault(const QString &path, QString *error)
{
    if (QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        return true;
    }
    // 部分麒麟/精简桌面环境 Qt 的 openUrl 返回失败：依次回退 xdg-open 与 gio open。
    if (QProcess::startDetached(QStringLiteral("xdg-open"), QStringList{path})) {
        return true;
    }
    if (QProcess::startDetached(QStringLiteral("gio"),
                                QStringList{QStringLiteral("open"), path})) {
        return true;
    }
    *error = QStringLiteral("无法用默认程序打开：%1").arg(path);
    return false;
}

QList<DesktopApp> DesktopLauncher::applications()
{
    const QStringList dirs = {
        QDir::homePath() + QStringLiteral("/.local/share/applications"),
        QStringLiteral("/usr/local/share/applications"),
        QStringLiteral("/usr/share/applications"),
    };
    QList<DesktopApp> apps;
    QSet<QString> seen;
    for (const QString &dirPath : dirs) {
        const QDir dir(dirPath);
        const QFileInfoList files =
            dir.entryInfoList(QStringList{QStringLiteral("*.desktop")}, QDir::Files, QDir::Name);
        for (const QFileInfo &file : files) {
            const DesktopApp app = parseDesktopFile(file.absoluteFilePath());
            if (app.name.isEmpty()) {
                continue;
            }
            const QString key = app.desktopId.isEmpty()
                                    ? app.name + QLatin1Char('\n') + app.exec
                                    : app.desktopId;
            if (seen.contains(key)) {
                continue;
            }
            seen.insert(key);
            apps.append(app);
        }
    }
    std::sort(apps.begin(), apps.end(), [](const DesktopApp &a, const DesktopApp &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return apps;
}

bool DesktopLauncher::launch(const DesktopApp &app, const QString &path, QString *error)
{
    QStringList rawTokens;
    if (!splitExec(app.exec, &rawTokens) || rawTokens.isEmpty()) {
        *error = QStringLiteral("无法解析应用启动命令");
        return false;
    }
    const QString quotedPath =
        path.contains(QLatin1Char(' ')) ? QStringLiteral("\"%1\"").arg(path) : path;
    QStringList tokens;
    for (const QString &raw : rawTokens) {
        if (raw == QStringLiteral("%i")) {
            continue;
        }
        QString token = raw;
        token.replace(QStringLiteral("%f"), quotedPath);
        token.replace(QStringLiteral("%F"), quotedPath);
        token.replace(QStringLiteral("%u"), quotedPath);
        token.replace(QStringLiteral("%U"), quotedPath);
        token.replace(QStringLiteral("%c"), app.name);
        if (token.contains(QStringLiteral("%k"))) {
            token.replace(QStringLiteral("%k"), QString());
        }
        if (token.contains(QLatin1Char('%'))) {
            continue;
        }
        tokens.append(token);
    }
    if (tokens.isEmpty()) {
        *error = QStringLiteral("应用启动命令无效");
        return false;
    }
    const QString program = tokens.takeFirst();
    if (!QProcess::startDetached(program, tokens)) {
        *error = QStringLiteral("无法启动 %1").arg(app.name);
        return false;
    }
    return true;
}

} // namespace platform
} // namespace miaolan
