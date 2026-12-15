#include "infra/PathUtils.h"

#include <QDir>

namespace miaolan {
namespace path {

QString clean(const QString &raw)
{
    if (raw.isEmpty()) {
        return raw;
    }
    QString cleaned = QDir::cleanPath(raw);
    if (cleaned.size() > 1 && cleaned.endsWith(QLatin1Char('/'))) {
        cleaned.chop(1);
    }
    return cleaned;
}

QString abbreviateHome(const QString &path, const QString &home)
{
    if (path.isEmpty() || home.isEmpty()) {
        return clean(path);
    }
    const QString cleanedPath = clean(path);
    const QString cleanedHome = clean(home);
    if (cleanedPath == cleanedHome) {
        return QStringLiteral("~");
    }
    if (cleanedPath.startsWith(cleanedHome + QLatin1Char('/'))) {
        return QStringLiteral("~") + cleanedPath.mid(cleanedHome.size());
    }
    return cleanedPath;
}

QString expandHome(const QString &path, const QString &home)
{
    if (path == QStringLiteral("~")) {
        return clean(home);
    }
    if (path.startsWith(QStringLiteral("~/"))) {
        return clean(home + path.mid(1));
    }
    return clean(path);
}

} // namespace path
} // namespace miaolan
