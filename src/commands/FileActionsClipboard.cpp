#include "commands/FileActions.h"

#include "infra/PathUtils.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QStringList>

namespace miaolan {
namespace commands {
namespace {

QString parentOf(const QString &path)
{
    const QString cleaned = path::clean(path);
    const int slash = cleaned.lastIndexOf(QLatin1Char('/'));
    if (slash < 0) {
        return QString();
    }
    if (slash == 0) {
        return QStringLiteral("/");
    }
    return cleaned.left(slash);
}

QString baseNameOf(const QString &path)
{
    const QString name = path::displayName(path);
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    return dot > 0 ? name.left(dot) : name;
}

QStringList meaningful(const QStringList &paths)
{
    QStringList result;
    for (const QString &item : paths) {
        const QString cleaned = path::clean(item);
        if (!cleaned.isEmpty()) {
            result.append(cleaned);
        }
    }
    return result;
}

void setClipboardLines(const QStringList &lines)
{
    QClipboard *clipboard = QGuiApplication::clipboard();
    if (clipboard && !lines.isEmpty()) {
        clipboard->setText(lines.join(QLatin1Char('\n')));
    }
}

} // namespace

void FileActions::copyPathsText(const QStringList &paths)
{
    setClipboardLines(meaningful(paths));
}

void FileActions::copyNamesText(const QStringList &paths)
{
    QStringList names;
    const QStringList items = meaningful(paths);
    for (const QString &item : items) {
        names.append(path::displayName(item));
    }
    setClipboardLines(names);
}

void FileActions::copyBaseNamesText(const QStringList &paths)
{
    QStringList names;
    const QStringList items = meaningful(paths);
    for (const QString &item : items) {
        names.append(baseNameOf(item));
    }
    setClipboardLines(names);
}

void FileActions::copyParentDirsText(const QStringList &paths)
{
    QStringList dirs;
    const QStringList items = meaningful(paths);
    for (const QString &item : items) {
        const QString parent = parentOf(item);
        if (!parent.isEmpty()) {
            dirs.append(parent);
        }
    }
    setClipboardLines(dirs);
}

} // namespace commands
} // namespace miaolan
