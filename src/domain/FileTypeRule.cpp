#include "domain/FileTypeRule.h"

#include "domain/SendToTarget.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonValue>
#include <QReadLocker>
#include <QReadWriteLock>
#include <QWriteLocker>

namespace miaolan {
namespace domain {
namespace {

bool isAsciiAlphaNum(QChar ch)
{
    const ushort code = ch.unicode();
    return (code >= 'a' && code <= 'z') || (code >= '0' && code <= '9');
}

bool isValidIconChar(QChar ch)
{
    const ushort code = ch.unicode();
    return (code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z')
           || (code >= '0' && code <= '9') || ch == QLatin1Char('-') || ch == QLatin1Char('_')
           || ch == QLatin1Char('+') || ch == QLatin1Char('.');
}

bool isHexDigit(QChar ch)
{
    const ushort code = ch.toLower().unicode();
    return (code >= '0' && code <= '9') || (code >= 'a' && code <= 'f');
}

QString kindKeyOrEmpty(FileKind kind)
{
    switch (kind) {
    case FileKind::Document:
        return QStringLiteral("document");
    case FileKind::Image:
        return QStringLiteral("image");
    case FileKind::Video:
        return QStringLiteral("video");
    case FileKind::Audio:
        return QStringLiteral("audio");
    case FileKind::Archive:
        return QStringLiteral("archive");
    case FileKind::Other:
        return QStringLiteral("other");
    case FileKind::Folder:
        break;
    }
    return QString();
}

QReadWriteLock &ruleLock()
{
    static QReadWriteLock lock;
    return lock;
}

QHash<QString, FileTypeRule> &activeRules()
{
    static QHash<QString, FileTypeRule> rules;
    return rules;
}

} // namespace

QString normalizeFileTypeSuffix(const QString &raw)
{
    QString suffix = raw.trimmed();
    if (suffix.startsWith(QLatin1Char('.'))) {
        suffix.remove(0, 1);
    }
    suffix = suffix.toLower();
    if (suffix.isEmpty() || suffix.size() > FileTypeRule::kMaxSuffixLength) {
        return QString();
    }
    for (const QChar ch : suffix) {
        if (!isAsciiAlphaNum(ch) && ch != QLatin1Char('_') && ch != QLatin1Char('-')
            && ch != QLatin1Char('+')) {
            return QString();
        }
    }
    return suffix;
}

QString normalizeFileTypeColor(const QString &raw)
{
    const QString text = raw.trimmed();
    if (text.isEmpty() || !text.startsWith(QLatin1Char('#'))) {
        return QString();
    }
    const int digits = text.size() - 1;
    if (digits != 3 && digits != 6) {
        return QString();
    }
    for (int i = 1; i < text.size(); ++i) {
        if (!isHexDigit(text.at(i))) {
            return QString();
        }
    }
    if (digits == 3) {
        QString expanded = QStringLiteral("#");
        for (int i = 1; i < text.size(); ++i) {
            expanded.append(text.at(i));
            expanded.append(text.at(i));
        }
        return expanded.toUpper();
    }
    return text.toUpper();
}

bool isValidFileTypeColor(const QString &raw)
{
    const QString text = raw.trimmed();
    return text.isEmpty() || !normalizeFileTypeColor(text).isEmpty();
}

bool isValidFileTypeIconName(const QString &raw)
{
    const QString text = raw.trimmed();
    if (text.isEmpty()) {
        return true;
    }
    if (text.size() > FileTypeRule::kMaxIconNameLength) {
        return false;
    }
    for (const QChar ch : text) {
        if (!isValidIconChar(ch)) {
            return false;
        }
    }
    return true;
}

QString fileKindKey(FileKind kind)
{
    switch (kind) {
    case FileKind::Folder:
        return QStringLiteral("folder");
    case FileKind::Document:
    case FileKind::Image:
    case FileKind::Video:
    case FileKind::Audio:
    case FileKind::Archive:
    case FileKind::Other:
        break;
    }
    return kindKeyOrEmpty(kind);
}

bool fileKindFromKey(const QString &key, FileKind *kind)
{
    const QString text = key.trimmed().toLower();
    FileKind parsed = FileKind::Other;
    if (text == QStringLiteral("document")) {
        parsed = FileKind::Document;
    } else if (text == QStringLiteral("image")) {
        parsed = FileKind::Image;
    } else if (text == QStringLiteral("video")) {
        parsed = FileKind::Video;
    } else if (text == QStringLiteral("audio")) {
        parsed = FileKind::Audio;
    } else if (text == QStringLiteral("archive")) {
        parsed = FileKind::Archive;
    } else if (text == QStringLiteral("other")) {
        parsed = FileKind::Other;
    } else {
        return false;
    }
    if (kind) {
        *kind = parsed;
    }
    return true;
}

bool normalizeFileTypeRule(const FileTypeRule &raw, FileTypeRule *normalized, QString *error)
{
    FileTypeRule result;
    result.suffix = normalizeFileTypeSuffix(raw.suffix);
    if (result.suffix.isEmpty()) {
        if (error) {
            *error = QStringLiteral("扩展名不能为空，只能包含字母、数字、+、-、_（不超过 %1 个字符）")
                         .arg(FileTypeRule::kMaxSuffixLength);
        }
        return false;
    }
    if (raw.kind == FileKind::Folder) {
        if (error) {
            *error = QStringLiteral("自定义文件类型的类别不能是文件夹");
        }
        return false;
    }
    if (fileKindKey(raw.kind).isEmpty()) {
        if (error) {
            *error = QStringLiteral("未知的文件类别");
        }
        return false;
    }
    result.kind = raw.kind;
    if (!isValidFileTypeIconName(raw.iconName)) {
        if (error) {
            *error = QStringLiteral("图标名只能包含字母、数字、-、_、+、.，且不超过 %1 个字符")
                         .arg(FileTypeRule::kMaxIconNameLength);
        }
        return false;
    }
    result.iconName = raw.iconName.trimmed();
    if (!isValidFileTypeColor(raw.color)) {
        if (error) {
            *error = QStringLiteral("行颜色应为 #RGB 或 #RRGGBB");
        }
        return false;
    }
    result.color = normalizeFileTypeColor(raw.color);
    result.command = raw.command.trimmed();
    if (result.command.isEmpty()) {
        if (!raw.arguments.isEmpty()) {
            if (error) {
                *error = QStringLiteral("未设置打开命令时不能填写参数模板");
            }
            return false;
        }
    } else {
        if (!isValidSendToCommand(result.command)) {
            if (error) {
                *error = QStringLiteral("打开命令不能为空，且不超过 %1 个字符")
                             .arg(SendToTarget::kMaxCommandLength);
            }
            return false;
        }
        if (result.command.contains(QLatin1Char('/')) && !result.command.startsWith(QLatin1Char('/'))) {
            if (error) {
                *error = QStringLiteral("打开命令为路径时须使用绝对路径，或仅填写 PATH 中的命令名");
            }
            return false;
        }
        if (raw.arguments.size() > FileTypeRule::kMaxArguments) {
            if (error) {
                *error = QStringLiteral("参数模板不能超过 %1 个").arg(FileTypeRule::kMaxArguments);
            }
            return false;
        }
        for (const QString &arg : raw.arguments) {
            if (!isValidSendToArgument(arg)) {
                if (error) {
                    *error = QStringLiteral("参数模板过长或包含非法字符");
                }
                return false;
            }
        }
        result.arguments = raw.arguments;
    }
    if (normalized) {
        *normalized = result;
    }
    return true;
}

bool FileTypeRule::isValid() const
{
    FileTypeRule check;
    if (!normalizeFileTypeRule(*this, &check, nullptr)) {
        return false;
    }
    return check.suffix == suffix && check.kind == kind && check.iconName == iconName
           && check.color == color && check.command == command
           && check.arguments == arguments;
}

bool FileTypeRule::operator==(const FileTypeRule &other) const
{
    return suffix == other.suffix && kind == other.kind && iconName == other.iconName
           && color == other.color && command == other.command && arguments == other.arguments;
}

QJsonObject FileTypeRule::toJson() const
{
    QJsonObject object;
    object.insert(QStringLiteral("suffix"), suffix);
    object.insert(QStringLiteral("kind"), fileKindKey(kind));
    if (!iconName.isEmpty()) {
        object.insert(QStringLiteral("iconName"), iconName);
    }
    if (!color.isEmpty()) {
        object.insert(QStringLiteral("color"), color);
    }
    if (!command.isEmpty()) {
        object.insert(QStringLiteral("command"), command);
        if (!arguments.isEmpty()) {
            QJsonArray array;
            for (const QString &arg : arguments) {
                array.append(arg);
            }
            object.insert(QStringLiteral("arguments"), array);
        }
    }
    return object;
}

FileTypeRule FileTypeRule::fromJson(const QJsonObject &object)
{
    const QJsonValue suffixValue = object.value(QStringLiteral("suffix"));
    const QJsonValue kindValue = object.value(QStringLiteral("kind"));
    if (!suffixValue.isString() || !kindValue.isString()) {
        return FileTypeRule();
    }
    FileTypeRule raw;
    raw.suffix = suffixValue.toString();
    if (!fileKindFromKey(kindValue.toString(), &raw.kind)) {
        return FileTypeRule();
    }
    const QJsonValue iconValue = object.value(QStringLiteral("iconName"));
    if (!iconValue.isUndefined()) {
        if (!iconValue.isString()) {
            return FileTypeRule();
        }
        raw.iconName = iconValue.toString();
    }
    const QJsonValue colorValue = object.value(QStringLiteral("color"));
    if (!colorValue.isUndefined()) {
        if (!colorValue.isString()) {
            return FileTypeRule();
        }
        raw.color = colorValue.toString();
    }
    const QJsonValue commandValue = object.value(QStringLiteral("command"));
    if (!commandValue.isUndefined()) {
        if (!commandValue.isString()) {
            return FileTypeRule();
        }
        raw.command = commandValue.toString();
    }
    const QJsonValue argsValue = object.value(QStringLiteral("arguments"));
    if (!argsValue.isUndefined()) {
        if (!argsValue.isArray()) {
            return FileTypeRule();
        }
        const QJsonArray array = argsValue.toArray();
        for (const QJsonValue &entry : array) {
            if (!entry.isString()) {
                return FileTypeRule();
            }
            raw.arguments.append(entry.toString());
        }
    }
    FileTypeRule normalized;
    if (!normalizeFileTypeRule(raw, &normalized, nullptr)) {
        return FileTypeRule();
    }
    return normalized;
}

void setActiveFileTypeRules(const QList<FileTypeRule> &rules)
{
    QHash<QString, FileTypeRule> next;
    for (const FileTypeRule &rule : rules) {
        FileTypeRule normalized;
        if (normalizeFileTypeRule(rule, &normalized, nullptr)) {
            next.insert(normalized.suffix, normalized);
        }
    }
    QWriteLocker locker(&ruleLock());
    activeRules() = next;
}

QList<FileTypeRule> activeFileTypeRules()
{
    QReadLocker locker(&ruleLock());
    return activeRules().values();
}

bool activeFileTypeRuleForSuffix(const QString &suffix, FileTypeRule *out)
{
    const QString key = normalizeFileTypeSuffix(suffix);
    if (key.isEmpty()) {
        return false;
    }
    QReadLocker locker(&ruleLock());
    const auto found = activeRules().constFind(key);
    if (found == activeRules().constEnd()) {
        return false;
    }
    if (out) {
        *out = found.value();
    }
    return true;
}

bool activeFileTypeRuleForName(const QString &name, FileTypeRule *out)
{
    return activeFileTypeRuleForSuffix(fileSuffixOf(name), out);
}

} // namespace domain
} // namespace miaolan
