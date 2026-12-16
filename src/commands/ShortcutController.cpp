#include "commands/ShortcutController.h"

#include "commands/CommandRegistry.h"
#include "services/settings/SettingsStore.h"

#include <QJsonObject>
#include <QJsonValue>

namespace miaolan {
namespace commands {

ShortcutController::ShortcutController(CommandRegistry *registry,
                                       services::SettingsStore *settings, QObject *parent)
    : QObject(parent),
      m_registry(registry),
      m_settings(settings)
{
}

void ShortcutController::load()
{
    if (!m_registry || !m_settings) {
        return;
    }
    const QJsonValue value = m_settings->value(QStringLiteral("shortcuts"));
    if (value.isObject()) {
        m_registry->applyShortcutOverrides(value.toObject());
    }
}

bool ShortcutController::persist(QString *error)
{
    if (!m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    m_settings->setValue(QStringLiteral("shortcuts"), m_registry->shortcutOverrides());
    return m_settings->save(error);
}

void ShortcutController::syncSettingsRoot()
{
    if (m_settings) {
        m_settings->setValue(QStringLiteral("shortcuts"), m_registry->shortcutOverrides());
    }
}

// 手动修改快捷键后不再是某个预置方案，清空方案标记；失败时与覆盖一起回滚。
static QJsonValue clearActiveScheme(services::SettingsStore *settings)
{
    if (!settings) {
        return QJsonValue();
    }
    const QJsonValue previous = settings->value(QStringLiteral("shortcutScheme"));
    if (!previous.toString().isEmpty()) {
        settings->setValue(QStringLiteral("shortcutScheme"), QString());
    }
    return previous;
}

static void restoreActiveScheme(services::SettingsStore *settings, const QJsonValue &previous)
{
    if (settings) {
        settings->setValue(QStringLiteral("shortcutScheme"), previous);
    }
}

bool ShortcutController::setShortcut(const QString &id, const QKeySequence &sequence,
                                     QString *error)
{
    if (!m_registry) {
        if (error) {
            *error = tr("命令注册表不可用");
        }
        return false;
    }
    if (!m_registry->hasCommand(id)) {
        if (error) {
            *error = tr("未知命令：%1").arg(id);
        }
        return false;
    }
    if (!sequence.isEmpty()) {
        const QString owner = m_registry->commandUsingShortcut(sequence, id);
        if (!owner.isEmpty()) {
            if (error) {
                *error = tr("快捷键 %1 已被「%2」占用")
                             .arg(sequence.toString(QKeySequence::NativeText),
                                  m_registry->title(owner));
            }
            return false;
        }
    }

    const bool hadOverride = m_registry->hasShortcutOverride(id);
    const QKeySequence previousOverride = hadOverride ? m_registry->shortcut(id) : QKeySequence();
    if (!m_registry->setShortcutOverride(id, sequence)) {
        return true; // 与当前生效值一致，无需写盘
    }
    const QJsonValue previousScheme = clearActiveScheme(m_settings);
    if (!persist(error)) {
        // 写盘失败：回滚内存覆盖与配置快照，避免留下半改状态。
        if (hadOverride) {
            m_registry->setShortcutOverride(id, previousOverride);
        } else {
            m_registry->clearShortcutOverride(id);
        }
        restoreActiveScheme(m_settings, previousScheme);
        syncSettingsRoot();
        return false;
    }
    return true;
}

bool ShortcutController::resetShortcut(const QString &id, QString *error)
{
    if (!m_registry) {
        if (error) {
            *error = tr("命令注册表不可用");
        }
        return false;
    }
    if (!m_registry->hasCommand(id)) {
        if (error) {
            *error = tr("未知命令：%1").arg(id);
        }
        return false;
    }
    const bool hadOverride = m_registry->hasShortcutOverride(id);
    const QKeySequence previousOverride = hadOverride ? m_registry->shortcut(id) : QKeySequence();
    if (!m_registry->clearShortcutOverride(id)) {
        return true;
    }
    const QJsonValue previousScheme = clearActiveScheme(m_settings);
    if (!persist(error)) {
        if (hadOverride) {
            m_registry->setShortcutOverride(id, previousOverride);
        }
        restoreActiveScheme(m_settings, previousScheme);
        syncSettingsRoot();
        return false;
    }
    return true;
}

bool ShortcutController::resetAll(QString *error)
{
    if (!m_registry) {
        if (error) {
            *error = tr("命令注册表不可用");
        }
        return false;
    }
    const QJsonObject previous = m_registry->shortcutOverrides();
    if (previous.isEmpty()) {
        return true;
    }
    m_registry->clearAllShortcutOverrides();
    const QJsonValue previousScheme = m_settings
        ? m_settings->value(QStringLiteral("shortcutScheme"))
        : QJsonValue();
    if (m_settings) {
        m_settings->setValue(QStringLiteral("shortcutScheme"), QStringLiteral("default"));
    }
    if (!persist(error)) {
        m_registry->applyShortcutOverrides(previous);
        restoreActiveScheme(m_settings, previousScheme);
        syncSettingsRoot();
        return false;
    }
    return true;
}

} // namespace commands
} // namespace miaolan
