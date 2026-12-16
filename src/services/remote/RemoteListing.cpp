#include "services/remote/RemoteClient.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QRegularExpression>
#include <QStringList>
#include <QTextCodec>
#include <QTime>

namespace miaolan {
namespace services {
namespace {

QString decodeList(const QByteArray &buffer, const QString &encoding)
{
    const QString name = encoding.trimmed();
    if (name.contains(QStringLiteral("GBK"), Qt::CaseInsensitive)
        || name.contains(QStringLiteral("GB2312"), Qt::CaseInsensitive)
        || name.contains(QStringLiteral("GB18030"), Qt::CaseInsensitive)) {
        QTextCodec *codec = QTextCodec::codecForName("GB18030");
        if (codec) {
            return codec->toUnicode(buffer);
        }
    }
    return QString::fromUtf8(buffer);
}

bool parseMlsd(const QString &line, domain::RemoteEntry *entry)
{
    if (!line.contains(QLatin1Char(';')) || !entry) {
        return false;
    }
    QStringList parts = line.split(QLatin1Char(';'));
    const QString name = parts.takeLast().trimmed();
    if (name.isEmpty()) {
        return false;
    }
    QHash<QString, QString> facts;
    for (const QString &part : parts) {
        const int eq = part.indexOf(QLatin1Char('='));
        if (eq > 0) {
            facts.insert(part.left(eq).trimmed().toLower(), part.mid(eq + 1).trimmed());
        }
    }
    entry->name = name;
    entry->isDir = facts.value(QStringLiteral("type")).compare(QStringLiteral("dir"),
                                                               Qt::CaseInsensitive) == 0;
    entry->size = facts.value(QStringLiteral("size")).toLongLong();
    const QString modify = facts.value(QStringLiteral("modify"));
    if (modify.size() >= 14) {
        const QDateTime dt =
            QDateTime::fromString(modify.left(14), QStringLiteral("yyyyMMddHHmmss"));
        entry->mtime = dt.isValid() ? dt.toSecsSinceEpoch() : 0;
    }
    return true;
}

int monthNumber(const QString &name)
{
    static const QStringList months = {
        QStringLiteral("Jan"), QStringLiteral("Feb"), QStringLiteral("Mar"),
        QStringLiteral("Apr"), QStringLiteral("May"), QStringLiteral("Jun"),
        QStringLiteral("Jul"), QStringLiteral("Aug"), QStringLiteral("Sep"),
        QStringLiteral("Oct"), QStringLiteral("Nov"), QStringLiteral("Dec")
    };
    for (int i = 0; i < months.size(); ++i) {
        if (name.compare(months.at(i), Qt::CaseInsensitive) == 0) {
            return i + 1;
        }
    }
    return 0;
}

bool parseUnix(const QString &line, domain::RemoteEntry *entry)
{
    static const QRegularExpression re(
        QStringLiteral("^([dl\\-])(?:[rwxstST\\-]+)\\s+\\d+\\s+\\S+\\s+\\S+\\s+(\\d+)\\s+"
                       "([A-Za-z]{3}\\s+\\d{1,2}\\s+(?:\\d{4}|\\d{1,2}:\\d{2}))\\s+(.+)$"));
    const QRegularExpressionMatch match = re.match(line);
    if (!match.hasMatch()) {
        return false;
    }
    entry->isDir = match.captured(1) == QStringLiteral("d");
    entry->size = match.captured(2).toLongLong();
    QString name = match.captured(4).trimmed();
    const int arrow = name.indexOf(QStringLiteral(" -> "));
    if (arrow > 0) {
        name = name.left(arrow);
    }
    entry->name = name;

    const QStringList dateParts = match.captured(3).split(QLatin1Char(' '), QString::SkipEmptyParts);
    if (dateParts.size() == 3) {
        const int month = monthNumber(dateParts.at(0));
        const int day = dateParts.at(1).toInt();
        int year = QDate::currentDate().year();
        QTime time(0, 0);
        if (dateParts.at(2).contains(QLatin1Char(':'))) {
            time = QTime::fromString(dateParts.at(2), QStringLiteral("hh:mm"));
        } else {
            year = dateParts.at(2).toInt();
        }
        const QDate date(year, month, day);
        if (date.isValid() && time.isValid()) {
            entry->mtime = QDateTime(date, time).toSecsSinceEpoch();
        }
    }
    return true;
}

bool parseDos(const QString &line, domain::RemoteEntry *entry)
{
    static const QRegularExpression re(
        QStringLiteral("^(\\d{2})-(\\d{2})-(\\d{2,4})\\s+(\\d{1,2}:\\d{2})(AM|PM)?\\s+"
                       "(<DIR>|\\d+)\\s+(.+)$"));
    const QRegularExpressionMatch match = re.match(line);
    if (!match.hasMatch()) {
        return false;
    }
    int year = match.captured(3).toInt();
    if (year < 100) {
        year += 2000;
    }
    QTime time = QTime::fromString(match.captured(4), QStringLiteral("h:mm"));
    const QString meridiem = match.captured(5).toUpper();
    if (meridiem == QStringLiteral("PM") && time.hour() < 12) {
        time.setHMS(time.hour() + 12, time.minute(), 0);
    }
    if (meridiem == QStringLiteral("AM") && time.hour() == 12) {
        time.setHMS(0, time.minute(), 0);
    }
    const QDate date(year, match.captured(1).toInt(), match.captured(2).toInt());
    const QString marker = match.captured(6);
    entry->isDir = marker.compare(QStringLiteral("<DIR>"), Qt::CaseInsensitive) == 0;
    entry->size = entry->isDir ? 0 : marker.toLongLong();
    entry->name = match.captured(7).trimmed();
    entry->mtime = date.isValid() && time.isValid() ? QDateTime(date, time).toSecsSinceEpoch() : 0;
    return true;
}

} // namespace

QVector<domain::RemoteEntry> RemoteClient::parseListing(const QByteArray &data,
                                                        const QString &encoding)
{
    QVector<domain::RemoteEntry> out;
    const QString text = decodeList(data, encoding);
    const QStringList lines = text.split(QLatin1Char('\n'), QString::SkipEmptyParts);
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        domain::RemoteEntry entry;
        if (parseMlsd(line, &entry) || parseUnix(line, &entry) || parseDos(line, &entry)) {
            if (entry.name.isEmpty() || entry.name == QStringLiteral(".")
                || entry.name == QStringLiteral("..")) {
                continue;
            }
            out.append(entry);
        }
    }
    return out;
}

} // namespace services
} // namespace miaolan
