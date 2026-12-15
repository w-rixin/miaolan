#include "services/rename/RenameTemplate.h"

namespace miaolan {
namespace services {

void splitFileName(const QString &name, QString *baseName, QString *extension)
{
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot > 0 && dot < name.size() - 1) {
        if (baseName) {
            *baseName = name.left(dot);
        }
        if (extension) {
            *extension = name.mid(dot);
        }
        return;
    }
    if (baseName) {
        *baseName = name;
    }
    if (extension) {
        extension->clear();
    }
}

QString expandRenameTemplate(const QString &nameTemplate, const QString &baseName,
                             const QString &extension, int number, const QString &dateStamp)
{
    QString output;
    output.reserve(nameTemplate.size() + baseName.size() + 8);
    const int length = nameTemplate.size();
    int index = 0;
    while (index < length) {
        const QChar current = nameTemplate.at(index);
        if (current == QLatin1Char('{')) {
            if (index + 1 < length && nameTemplate.at(index + 1) == QLatin1Char('{')) {
                output.append(QLatin1Char('{'));
                index += 2;
                continue;
            }
            const int close = nameTemplate.indexOf(QLatin1Char('}'), index + 1);
            if (close < 0) {
                output.append(nameTemplate.mid(index));
                break;
            }
            const QString token = nameTemplate.mid(index + 1, close - index - 1);
            const QString raw = nameTemplate.mid(index, close - index + 1);
            if (token == QStringLiteral("name")) {
                output.append(baseName);
            } else if (token == QStringLiteral("ext")) {
                output.append(extension);
            } else if (token == QStringLiteral("date")) {
                output.append(dateStamp);
            } else if (token == QStringLiteral("n")) {
                output.append(QString::number(number));
            } else if (token.startsWith(QStringLiteral("n:"))) {
                bool ok = false;
                const int width = token.mid(2).toInt(&ok);
                if (ok && width > 0 && width <= 20) {
                    output.append(QString::number(number).rightJustified(width, QLatin1Char('0')));
                } else {
                    output.append(raw);
                }
            } else {
                output.append(raw);
            }
            index = close + 1;
            continue;
        }
        if (current == QLatin1Char('}') && index + 1 < length
            && nameTemplate.at(index + 1) == QLatin1Char('}')) {
            output.append(QLatin1Char('}'));
            index += 2;
            continue;
        }
        output.append(current);
        ++index;
    }
    return output;
}

} // namespace services
} // namespace miaolan
