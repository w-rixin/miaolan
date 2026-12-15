#include "domain/SendToTarget.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonValue>

namespace miaolan {
namespace domain {
namespace {

bool isAllowedIdChar(QChar ch)
{
    const ushort code = ch.unicode();
    return (code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z')
           || (code >= '0' && code <= '9') || code == '-' || code == '_';
}

bool hasControlChar(const QString &text, bool allowTab)
{
    for (const QChar ch : text) {
        const ushort code = ch.unicode();
        if (code == 0x7f || (code < 0x20 && !(allowTab && code == '\t'))) {
            return true;
        }
    }
    return false;
}

bool containsPathToken(const QString &tpl)
{
    for (int i = 0; i < tpl.size(); ++i) {
        if (tpl.at(i) != QLatin1Char('%') || i + 1 >= tpl.size()) {
            continue;
        }
        const QChar next = tpl.at(i + 1);
        if (next == QLatin1Char('%')) {
            ++i; // 跳过转义的百分号
            continue;
        }
        if (next == QLatin1Char('f')) {
            return true;
        }
        ++i;
    }
    return false;
}

QString applyTokens(const QString &tpl, const QString &path, bool hasPath, const QString &directory,
                    const QString &firstBase)
{
    QString out;
    out.reserve(tpl.size() + path.size());
    for (int i = 0; i < tpl.size(); ++i) {
        const QChar ch = tpl.at(i);
        if (ch != QLatin1Char('%') || i + 1 >= tpl.size()) {
            out.append(ch);
            continue;
        }
        const QChar next = tpl.at(++i);
        if (next == QLatin1Char('%')) {
            out.append(QLatin1Char('%'));
        } else if (next == QLatin1Char('f')) {
            if (hasPath) {
                out.append(path);
            }
        } else if (next == QLatin1Char('d')) {
            out.append(directory);
        } else if (next == QLatin1Char('n')) {
            out.append(firstBase);
        } else {
            out.append(QLatin1Char('%'));
            out.append(next);
        }
    }
    return out;
}

} // namespace

QString normalizeSendToId(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 64) {
        return QString();
    }
    for (const QChar ch : trimmed) {
        if (!isAllowedIdChar(ch)) {
            return QString();
        }
    }
    return trimmed;
}

QString normalizeSendToName(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > SendToTarget::kMaxNameLength) {
        return QString();
    }
    if (hasControlChar(trimmed, false)) {
        return QString();
    }
    return trimmed;
}

bool isValidSendToCommand(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > SendToTarget::kMaxCommandLength) {
        return false;
    }
    return !hasControlChar(trimmed, true);
}

bool isValidSendToArgument(const QString &raw)
{
    if (raw.size() > SendToTarget::kMaxArgumentLength) {
        return false;
    }
    for (const QChar ch : raw) {
        if (ch.unicode() == 0) {
            return false;
        }
    }
    return true;
}

bool SendToTarget::isValid() const
{
    if (normalizeSendToId(id) != id || id.isEmpty()) {
        return false;
    }
    if (normalizeSendToName(name).isEmpty()) {
        return false;
    }
    if (!isValidSendToCommand(command)) {
        return false;
    }
    if (arguments.size() > kMaxArguments) {
        return false;
    }
    for (const QString &arg : arguments) {
        if (!isValidSendToArgument(arg)) {
            return false;
        }
    }
    return true;
}

bool SendToTarget::operator==(const SendToTarget &other) const
{
    return id == other.id && name == other.name && command == other.command
           && arguments == other.arguments;
}

QJsonObject SendToTarget::toJson() const
{
    QJsonObject object;
    object.insert(QStringLiteral("id"), id);
    object.insert(QStringLiteral("name"), name);
    object.insert(QStringLiteral("command"), command);
    object.insert(QStringLiteral("arguments"), QJsonArray::fromStringList(arguments));
    return object;
}

SendToTarget SendToTarget::fromJson(const QJsonObject &object)
{
    const QJsonValue idValue = object.value(QStringLiteral("id"));
    const QJsonValue nameValue = object.value(QStringLiteral("name"));
    const QJsonValue commandValue = object.value(QStringLiteral("command"));
    if (!idValue.isString() || !nameValue.isString() || !commandValue.isString()) {
        return SendToTarget();
    }

    SendToTarget target;
    target.id = normalizeSendToId(idValue.toString());
    target.name = normalizeSendToName(nameValue.toString());
    target.command = commandValue.toString().trimmed();
    if (target.id.isEmpty() || target.name.isEmpty() || !isValidSendToCommand(target.command)) {
        return SendToTarget();
    }

    const QJsonValue argsValue = object.value(QStringLiteral("arguments"));
    if (!argsValue.isUndefined() && !argsValue.isNull()) {
        if (!argsValue.isArray()) {
            return SendToTarget();
        }
        const QJsonArray array = argsValue.toArray();
        if (array.size() > kMaxArguments) {
            return SendToTarget();
        }
        for (const QJsonValue &value : array) {
            if (!value.isString() || !isValidSendToArgument(value.toString())) {
                return SendToTarget();
            }
            target.arguments.append(value.toString());
        }
    }
    return target;
}

QStringList expandSendToArguments(const QStringList &templates, const QStringList &paths,
                                  const QString &directory)
{
    const QString dir = directory.trimmed();
    QString firstBase;
    if (!paths.isEmpty()) {
        firstBase = QFileInfo(paths.first()).fileName();
        if (firstBase.isEmpty()) {
            firstBase = paths.first(); // 根目录等没有文件名的路径
        }
    }

    bool usedPath = false;
    QStringList result;
    for (const QString &tpl : templates) {
        if (!containsPathToken(tpl)) {
            result.append(applyTokens(tpl, QString(), false, dir, firstBase));
            continue;
        }
        usedPath = true;
        if (paths.isEmpty()) {
            result.append(applyTokens(tpl, QString(), false, dir, firstBase));
            continue;
        }
        for (const QString &path : paths) {
            result.append(applyTokens(tpl, path, true, dir, firstBase));
        }
    }
    if (!usedPath) {
        result.append(paths);
    }
    return result;
}

} // namespace domain
} // namespace miaolan
