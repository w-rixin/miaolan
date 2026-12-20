#include "commands/AppearanceController.h"

#include "services/settings/SettingsStore.h"

#include <QDebug>
#include <QJsonObject>
#include <QJsonValue>

#include <algorithm>

namespace miaolan {
namespace commands {
namespace {

const char kAppearanceKey[] = "appearance";
const char kModeKey[] = "mode";
const char kCustomKey[] = "custom";
const char kSessionKey[] = "session";
const char kRestoreKey[] = "restore";
const char kViewKey[] = "view";
const char kDensityKey[] = "density";
const char kIconSideKey[] = "iconSide";
const char kFontPointSizeKey[] = "fontPointSize";
const char kNavigateFadeKey[] = "navigateFade";

} // namespace

AppearanceController::AppearanceController(services::SettingsStore *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
    load();
}

void AppearanceController::setMode(domain::ThemeMode mode)
{
    if (mode == m_mode) {
        return;
    }
    m_mode = mode;
    persist();
    emit themeChanged();
}

void AppearanceController::setCustomTokens(const domain::ThemeTokens &tokens)
{
    const domain::ThemeTokens cleaned = tokens.sanitized();
    if (cleaned.toJson() == m_custom.toJson()) {
        return;
    }
    m_custom = cleaned;
    persist();
    emit themeChanged();
}

void AppearanceController::clearCustomTokens()
{
    setCustomTokens(domain::ThemeTokens());
}

void AppearanceController::setDensity(int density)
{
    density = qBound(0, density, 2);
    if (m_density == density) {
        return;
    }
    m_density = density;
    persistView();
    emit viewDensityChanged();
}

void AppearanceController::setIconSide(int side)
{
    side = side <= 0 ? 0 : qBound(20, side, 128);
    if (m_iconSide == side) {
        return;
    }
    m_iconSide = side;
    persistView();
    emit viewDensityChanged();
}

void AppearanceController::setUiFontPointSize(int size)
{
    // 0 = 跟随系统默认；有效档位 8–20 磅。
    size = size <= 0 ? 0 : qBound(8, size, 20);
    if (m_fontPointSize == size) {
        return;
    }
    m_fontPointSize = size;
    persistView();
    emit uiFontChanged();
}

void AppearanceController::setNavigateFade(bool enabled)
{
    if (m_navigateFade == enabled) {
        return;
    }
    m_navigateFade = enabled;
    persistView();
}

void AppearanceController::setRestoreSession(bool enabled)
{
    if (m_restoreSession == enabled) {
        return;
    }
    m_restoreSession = enabled;
    persistRestoreSession();
}

void AppearanceController::load()
{
    m_mode = domain::ThemeMode::System;
    m_custom = domain::ThemeTokens();
    if (!m_settings) {
        return;
    }
    const QJsonValue value = m_settings->value(QString::fromLatin1(kAppearanceKey));
    if (value.isObject()) {
        const QJsonObject object = value.toObject();
        m_mode = domain::themeModeFromKey(object.value(QString::fromLatin1(kModeKey)).toString());
        const QJsonValue customValue = object.value(QString::fromLatin1(kCustomKey));
        if (customValue.isObject()) {
            m_custom = domain::ThemeTokens::fromJson(customValue.toObject());
        }
    }
    // 注意：外观对象缺省时不能提前返回——view/session 是独立顶层对象，
    // 否则未设置过主题时行高/字号/会话等设置全部读不到。
    const QJsonValue sessionValue = m_settings->value(QString::fromLatin1(kSessionKey));
    if (sessionValue.isObject()) {
        m_restoreSession =
            sessionValue.toObject().value(QString::fromLatin1(kRestoreKey)).toBool(true);
    }
    const QJsonValue viewValue = m_settings->value(QString::fromLatin1(kViewKey));
    if (viewValue.isObject()) {
        const QJsonObject view = viewValue.toObject();
        const int density = view.value(QString::fromLatin1(kDensityKey)).toInt(1);
        m_density = qBound(0, density, 2);
        m_iconSide = view.value(QString::fromLatin1(kIconSideKey)).toInt(0);
        if (m_iconSide > 0) {
            m_iconSide = qBound(20, m_iconSide, 128);
        }
        const int fontPointSize = view.value(QString::fromLatin1(kFontPointSizeKey)).toInt(0);
        m_fontPointSize = fontPointSize <= 0 ? 0 : qBound(8, fontPointSize, 20);
        m_navigateFade = view.value(QString::fromLatin1(kNavigateFadeKey)).toBool(true);
    }
}

void AppearanceController::persist()
{
    if (!m_settings) {
        return;
    }
    QJsonObject object;
    object.insert(QString::fromLatin1(kModeKey), domain::themeModeKey(m_mode));
    object.insert(QString::fromLatin1(kCustomKey), m_custom.toJson());
    m_settings->setValue(QString::fromLatin1(kAppearanceKey), object);
    QString error;
    if (!m_settings->save(&error)) {
        qWarning().noquote() << QStringLiteral("保存外观设置失败：%1").arg(error);
    }
}

void AppearanceController::persistView()
{
    if (!m_settings) {
        return;
    }
    QJsonObject object;
    object.insert(QString::fromLatin1(kDensityKey), m_density);
    object.insert(QString::fromLatin1(kIconSideKey), m_iconSide);
    object.insert(QString::fromLatin1(kFontPointSizeKey), m_fontPointSize);
    object.insert(QString::fromLatin1(kNavigateFadeKey), m_navigateFade);
    m_settings->setValue(QString::fromLatin1(kViewKey), object);
    QString error;
    if (!m_settings->save(&error)) {
        qWarning().noquote() << QStringLiteral("保存视图设置失败：%1").arg(error);
    }
}

void AppearanceController::persistRestoreSession()
{
    if (!m_settings) {
        return;
    }
    QJsonObject object;
    object.insert(QString::fromLatin1(kRestoreKey), m_restoreSession);
    m_settings->setValue(QString::fromLatin1(kSessionKey), object);
    QString error;
    if (!m_settings->save(&error)) {
        qWarning().noquote() << QStringLiteral("保存会话设置失败：%1").arg(error);
    }
}

} // namespace commands
} // namespace miaolan
