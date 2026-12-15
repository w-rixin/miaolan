#include "domain/ThemeTokens.h"

#include <QChar>
#include <QJsonValue>

namespace miaolan {
namespace domain {

QString normalizeThemeColor(const QString &value)
{
    const QString trimmed = value.trimmed();
    if (!trimmed.startsWith(QLatin1Char('#'))) {
        return QString();
    }
    const QString digits = trimmed.mid(1);
    if (digits.size() != 3 && digits.size() != 6 && digits.size() != 8) {
        return QString();
    }
    for (const QChar ch : digits) {
        const QChar lower = ch.toLower();
        const bool digit = lower >= QLatin1Char('0') && lower <= QLatin1Char('9');
        const bool letter = lower >= QLatin1Char('a') && lower <= QLatin1Char('f');
        if (!digit && !letter) {
            return QString();
        }
    }
    return trimmed.toLower();
}

ThemeTokens ThemeTokens::light()
{
    ThemeTokens tokens;
    tokens.bgWindow = QStringLiteral("#f0f0f0");
    tokens.bgSurface = QStringLiteral("#ffffff");
    tokens.bgSelected = QStringLiteral("#cfe3fa");
    tokens.fgPrimary = QStringLiteral("#1f2328");
    tokens.fgMuted = QStringLiteral("#6b7280");
    tokens.accent = QStringLiteral("#2f7de1");
    tokens.border = QStringLiteral("#c9cdd4");
    tokens.danger = QStringLiteral("#c0392b");
    tokens.warning = QStringLiteral("#b9770e");
    tokens.success = QStringLiteral("#1e8449");
    tokens.rowAlt = QStringLiteral("#f7f8fa");
    return tokens;
}

ThemeTokens ThemeTokens::dark()
{
    ThemeTokens tokens;
    tokens.bgWindow = QStringLiteral("#2b2f36");
    tokens.bgSurface = QStringLiteral("#1f2329");
    tokens.bgSelected = QStringLiteral("#2e5a8f");
    tokens.fgPrimary = QStringLiteral("#e8eaed");
    tokens.fgMuted = QStringLiteral("#a3a9b3");
    tokens.accent = QStringLiteral("#5b9bf0");
    tokens.border = QStringLiteral("#3f4650");
    tokens.danger = QStringLiteral("#e06c5b");
    tokens.warning = QStringLiteral("#e0a94a");
    tokens.success = QStringLiteral("#58b877");
    tokens.rowAlt = QStringLiteral("#262b32");
    return tokens;
}

bool ThemeTokens::isEmpty() const
{
    return bgWindow.trimmed().isEmpty() && bgSurface.trimmed().isEmpty()
           && bgSelected.trimmed().isEmpty() && fgPrimary.trimmed().isEmpty()
           && fgMuted.trimmed().isEmpty() && accent.trimmed().isEmpty()
           && border.trimmed().isEmpty() && danger.trimmed().isEmpty()
           && warning.trimmed().isEmpty() && success.trimmed().isEmpty()
           && rowAlt.trimmed().isEmpty();
}

ThemeTokens ThemeTokens::merged(const ThemeTokens &base, const ThemeTokens &overlay)
{
    ThemeTokens result = base.sanitized();
    const ThemeTokens extra = overlay.sanitized();
    auto take = [](QString &target, const QString &candidate) {
        if (!candidate.isEmpty()) {
            target = candidate;
        }
    };
    take(result.bgWindow, extra.bgWindow);
    take(result.bgSurface, extra.bgSurface);
    take(result.bgSelected, extra.bgSelected);
    take(result.fgPrimary, extra.fgPrimary);
    take(result.fgMuted, extra.fgMuted);
    take(result.accent, extra.accent);
    take(result.border, extra.border);
    take(result.danger, extra.danger);
    take(result.warning, extra.warning);
    take(result.success, extra.success);
    take(result.rowAlt, extra.rowAlt);
    return result;
}

ThemeTokens ThemeTokens::sanitized() const
{
    ThemeTokens result;
    result.bgWindow = normalizeThemeColor(bgWindow);
    result.bgSurface = normalizeThemeColor(bgSurface);
    result.bgSelected = normalizeThemeColor(bgSelected);
    result.fgPrimary = normalizeThemeColor(fgPrimary);
    result.fgMuted = normalizeThemeColor(fgMuted);
    result.accent = normalizeThemeColor(accent);
    result.border = normalizeThemeColor(border);
    result.danger = normalizeThemeColor(danger);
    result.warning = normalizeThemeColor(warning);
    result.success = normalizeThemeColor(success);
    result.rowAlt = normalizeThemeColor(rowAlt);
    return result;
}

QJsonObject ThemeTokens::toJson() const
{
    QJsonObject object;
    object.insert(QStringLiteral("bgWindow"), bgWindow);
    object.insert(QStringLiteral("bgSurface"), bgSurface);
    object.insert(QStringLiteral("bgSelected"), bgSelected);
    object.insert(QStringLiteral("fgPrimary"), fgPrimary);
    object.insert(QStringLiteral("fgMuted"), fgMuted);
    object.insert(QStringLiteral("accent"), accent);
    object.insert(QStringLiteral("border"), border);
    object.insert(QStringLiteral("danger"), danger);
    object.insert(QStringLiteral("warning"), warning);
    object.insert(QStringLiteral("success"), success);
    object.insert(QStringLiteral("rowAlt"), rowAlt);
    return object;
}

ThemeTokens ThemeTokens::fromJson(const QJsonObject &object)
{
    ThemeTokens tokens;
    tokens.bgWindow = object.value(QStringLiteral("bgWindow")).toString();
    tokens.bgSurface = object.value(QStringLiteral("bgSurface")).toString();
    tokens.bgSelected = object.value(QStringLiteral("bgSelected")).toString();
    tokens.fgPrimary = object.value(QStringLiteral("fgPrimary")).toString();
    tokens.fgMuted = object.value(QStringLiteral("fgMuted")).toString();
    tokens.accent = object.value(QStringLiteral("accent")).toString();
    tokens.border = object.value(QStringLiteral("border")).toString();
    tokens.danger = object.value(QStringLiteral("danger")).toString();
    tokens.warning = object.value(QStringLiteral("warning")).toString();
    tokens.success = object.value(QStringLiteral("success")).toString();
    tokens.rowAlt = object.value(QStringLiteral("rowAlt")).toString();
    return tokens.sanitized();
}

ThemeMode themeModeFromKey(const QString &key)
{
    const QString normalized = key.trimmed().toLower();
    if (normalized == QStringLiteral("light")) {
        return ThemeMode::Light;
    }
    if (normalized == QStringLiteral("dark")) {
        return ThemeMode::Dark;
    }
    return ThemeMode::System;
}

QString themeModeKey(ThemeMode mode)
{
    switch (mode) {
    case ThemeMode::Light:
        return QStringLiteral("light");
    case ThemeMode::Dark:
        return QStringLiteral("dark");
    case ThemeMode::System:
        break;
    }
    return QStringLiteral("system");
}

} // namespace domain
} // namespace miaolan
