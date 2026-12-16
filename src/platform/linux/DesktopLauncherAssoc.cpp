#include "platform/linux/DesktopLauncher.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMimeDatabase>
#include <QSet>
#include <QStringList>
#include <QTextStream>

namespace miaolan {
namespace platform {
namespace {

struct MimeAssoc {
    QStringList defaults;
    QStringList added;
    QSet<QString> removed;
};

QStringList splitDesktopIds(const QString &value)
{
    QStringList ids;
    const QStringList parts = value.split(QLatin1Char(';'), QString::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty() && !ids.contains(trimmed)) {
            ids.append(trimmed);
        }
    }
    return ids;
}

QStringList prependIds(const QStringList &front, const QStringList &back)
{
    QStringList result;
    for (const QString &id : front) {
        if (!result.contains(id)) {
            result.append(id);
        }
    }
    for (const QString &id : back) {
        if (!result.contains(id)) {
            result.append(id);
        }
    }
    return result;
}

// 解析 mimeapps.list（分节）/ mimeinfo.cache（[MIME Cache]）/ defaults.list（无节，mime=app）。
void parseAssociationFile(const QString &filePath, bool defaultsList,
                          QHash<QString, MimeAssoc> *assoc)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }
    QTextStream stream(&file);
    stream.setCodec("UTF-8");
    QString section;
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            section = line.mid(1, line.size() - 2).trimmed();
            continue;
        }
        const int equals = line.indexOf(QLatin1Char('='));
        if (equals <= 0) {
            continue;
        }
        const QStringList mimes =
            line.left(equals).trimmed().split(QLatin1Char(';'), QString::SkipEmptyParts);
        const QStringList ids = splitDesktopIds(line.mid(equals + 1));
        for (const QString &rawMime : mimes) {
            const QString mime = rawMime.trimmed();
            if (mime.isEmpty()) {
                continue;
            }
            MimeAssoc &entry = (*assoc)[mime];
            if (defaultsList) {
                if (!ids.isEmpty()) {
                    entry.added = prependIds(entry.added, ids);
                    if (entry.defaults.isEmpty()) {
                        entry.defaults = ids;
                    }
                }
            } else if (section == QStringLiteral("Default Applications")) {
                if (!ids.isEmpty()) {
                    entry.defaults = ids;
                }
            } else if (section == QStringLiteral("Removed Associations")) {
                for (const QString &id : ids) {
                    entry.removed.insert(id);
                    entry.added.removeAll(id);
                    entry.defaults.removeAll(id);
                }
            } else if (section == QStringLiteral("Added Associations")
                       || section == QStringLiteral("MIME Cache")) {
                entry.added = prependIds(ids, entry.added);
            }
        }
    }
}

QHash<QString, MimeAssoc> loadAssociations()
{
    QHash<QString, MimeAssoc> assoc;
    const QString home = QDir::homePath();
    // 低优先级 → 高优先级依次加载，后者覆盖前者。
    const QStringList mimeAppsFiles = {
        QStringLiteral("/usr/share/applications/mimeapps.list"),
        QStringLiteral("/usr/local/share/applications/mimeapps.list"),
        QStringLiteral("/etc/xdg/mimeapps.list"),
        home + QStringLiteral("/.local/share/applications/mimeapps.list"),
        home + QStringLiteral("/.config/mimeapps.list"),
    };
    for (const QString &file : mimeAppsFiles) {
        parseAssociationFile(file, false, &assoc);
    }
    for (const QString &file : {QStringLiteral("/usr/share/applications/mimeinfo.cache"),
                                QStringLiteral("/usr/local/share/applications/mimeinfo.cache"),
                                home + QStringLiteral("/.local/share/applications/mimeinfo.cache")}) {
        parseAssociationFile(file, false, &assoc);
    }
    parseAssociationFile(QStringLiteral("/usr/share/applications/defaults.list"), true, &assoc);
    parseAssociationFile(QStringLiteral("/etc/gnome/defaults.list"), true, &assoc);
    return assoc;
}

QStringList mimeNamesFor(const QString &path)
{
    QStringList names;
    const QMimeDatabase database;
    const QMimeType type = database.mimeTypeForFile(path, QMimeDatabase::MatchDefault);
    if (!type.isValid()) {
        return names;
    }
    names.append(type.name());
    // Qt 5.12 的 allAncestors() 返回字符串列表（Qt 6 才改为 QMimeType 列表）。
    const QStringList ancestors = type.allAncestors();
    for (const QString &ancestor : ancestors) {
        if (!ancestor.isEmpty() && !names.contains(ancestor)) {
            names.append(ancestor);
        }
    }
    return names;
}

} // namespace

QString DesktopLauncher::defaultAppId(const QString &path)
{
    const QHash<QString, MimeAssoc> assoc = loadAssociations();
    const QStringList mimes = mimeNamesFor(path);
    for (const QString &mime : mimes) {
        const auto it = assoc.constFind(mime);
        if (it == assoc.constEnd()) {
            continue;
        }
        for (const QString &id : it->defaults) {
            if (!it->removed.contains(id)) {
                return id;
            }
        }
    }
    return QString();
}

QList<DesktopApp> DesktopLauncher::applicationsFor(const QString &path)
{
    const QList<DesktopApp> all = applications();
    const QHash<QString, MimeAssoc> assoc = loadAssociations();
    const QStringList mimes = mimeNamesFor(path);
    const QString defaultId = defaultAppId(path);

    QHash<QString, DesktopApp> byId;
    for (const DesktopApp &app : all) {
        if (!app.desktopId.isEmpty() && !byId.contains(app.desktopId)) {
            byId.insert(app.desktopId, app);
        }
    }
    QList<DesktopApp> result;
    QSet<QString> used;
    auto appendId = [&](const QString &id, const QString &note) {
        if (used.contains(id)) {
            return;
        }
        const auto it = byId.constFind(id);
        if (it == byId.constEnd()) {
            return;
        }
        DesktopApp app = it.value();
        app.note = note;
        used.insert(id);
        result.append(app);
    };
    for (const QString &mime : mimes) {
        const auto it = assoc.constFind(mime);
        if (it == assoc.constEnd()) {
            continue;
        }
        for (const QString &id : it->defaults) {
            if (!it->removed.contains(id)) {
                appendId(id, id == defaultId ? QStringLiteral("系统默认") : QStringLiteral("系统推荐"));
            }
        }
    }
    for (const QString &mime : mimes) {
        const auto it = assoc.constFind(mime);
        if (it == assoc.constEnd()) {
            continue;
        }
        for (const QString &id : it->added) {
            if (!it->removed.contains(id)) {
                appendId(id, id == defaultId ? QStringLiteral("系统默认") : QStringLiteral("系统推荐"));
            }
        }
    }
    for (const DesktopApp &app : all) {
        if (app.desktopId.isEmpty() || !used.contains(app.desktopId)) {
            if (!app.desktopId.isEmpty()) {
                used.insert(app.desktopId);
            }
            result.append(app);
        }
    }
    return result;
}

} // namespace platform
} // namespace miaolan
