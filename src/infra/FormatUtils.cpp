#include "infra/FormatUtils.h"

#include <QDateTime>

namespace miaolan {
namespace infra {

QString formatByteSize(qint64 bytes)
{
    if (bytes < 0) {
        return QString();
    }
    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }
    static const char *const kUnits[] = {"KB", "MB", "GB", "TB", "PB"};
    double value = static_cast<double>(bytes) / 1024.0;
    int unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    const int precision = value >= 100.0 ? 0 : 1;
    return QStringLiteral("%1 %2")
        .arg(QString::number(value, 'f', precision), QString::fromLatin1(kUnits[unit]));
}

QString formatModifiedTime(qint64 epochSecs)
{
    if (epochSecs <= 0) {
        return QString();
    }
    return QDateTime::fromSecsSinceEpoch(epochSecs).toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

} // namespace infra
} // namespace miaolan
