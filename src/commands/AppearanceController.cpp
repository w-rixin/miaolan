#include "commands/AppearanceController.h"

#include "services/settings/SettingsStore.h"

#include <QDebug>
#include <QJsonObject>
#include <QJsonValue>

namespace miaolan {
namespace commands {
namespace {

const char kAppearanceKey[] = "appearance";
const char kModeKey[] = "mode";
const char kCustomKey[] = "custom";
const char kSessionKey[] = "session";
const char kRestoreKey[] = "restore";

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

bool AppearanceController::restoreSession() const
{
    return m_restoreSession;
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
    if (!value.isObject()) {
        return;
    }
    const QJsonObject object = value.toObject();
    m_mode = domain::themeModeFromKey(object.value(QString::fromLatin1(kModeKey)).toString());
    const QJsonValue customValue = object.value(QString::fromLatin1(kCustomKey));
    if (customValue.isObject()) {
        m_custom = domain::ThemeTokens::fromJson(customValue.toObject());
    }
    const QJsonValue sessionValue = m_settings->value(QString::fromLatin1(kSessionKey));
    if (sessionValue.isObject()) {
        m_restoreSession =
            sessionValue.toObject().value(QString::fromLatin1(kRestoreKey)).toBool(true);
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
