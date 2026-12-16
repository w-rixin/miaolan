#include "commands/GlobalHotkeyController.h"

#include "domain/GlobalShortcut.h"
#include "platform/linux/GlobalHotkey.h"
#include "services/settings/SettingsStore.h"

#include <QJsonValue>

namespace miaolan {
namespace commands {

GlobalHotkeyController::GlobalHotkeyController(platform::GlobalHotkey *hotkey,
                                               services::SettingsStore *settings, QObject *parent)
    : QObject(parent), m_hotkey(hotkey), m_settings(settings)
{
    if (m_hotkey) {
        connect(m_hotkey, &platform::GlobalHotkey::activated, this,
                &GlobalHotkeyController::activated);
    }
}

QString GlobalHotkeyController::shortcutText() const
{
    return m_sequence.toString(QKeySequence::PortableText);
}

bool GlobalHotkeyController::isActive() const
{
    return m_hotkey && m_hotkey->isRegistered() && !m_sequence.isEmpty();
}

void GlobalHotkeyController::load()
{
    QString text;
    if (m_settings) {
        const QJsonValue value = m_settings->value(QStringLiteral("globalHotkey"));
        if (value.isString()) {
            text = value.toString().trimmed();
        }
    }
    QKeySequence sequence;
    if (!text.isEmpty()) {
        const QKeySequence candidate =
            QKeySequence::fromString(text, QKeySequence::PortableText);
        const domain::GlobalShortcut parsed = domain::parseGlobalShortcut(candidate);
        if (parsed.valid) {
            sequence = candidate;
            if (m_hotkey) {
                // 启动时注册失败（被占用或非 X11 桌面）不视为配置错误：保留配置但不激活。
                m_hotkey->registerShortcut(sequence, nullptr);
            }
        }
    } else if (m_hotkey) {
        m_hotkey->unregisterShortcut();
    }
    m_sequence = sequence;
    emit shortcutChanged();
}

bool GlobalHotkeyController::setShortcut(const QKeySequence &sequence, QString *error)
{
    if (!m_hotkey) {
        if (error) {
            *error = tr("全局热键组件不可用");
        }
        return false;
    }
    if (sequence.isEmpty()) {
        return applyAndPersist(QKeySequence(), error);
    }
    const domain::GlobalShortcut parsed = domain::parseGlobalShortcut(sequence);
    if (!parsed.valid) {
        if (error) {
            *error = domain::globalShortcutErrorText(parsed.error);
        }
        return false;
    }
    return applyAndPersist(sequence, error);
}

bool GlobalHotkeyController::clearShortcut(QString *error)
{
    return setShortcut(QKeySequence(), error);
}

bool GlobalHotkeyController::applyAndPersist(const QKeySequence &sequence, QString *error)
{
    const QKeySequence previous = m_sequence;
    if (sequence.isEmpty()) {
        m_hotkey->unregisterShortcut();
    } else if (!m_hotkey->registerShortcut(sequence, error)) {
        // 注册失败：尽力恢复原热键（恢复失败则保持未注册）。
        if (!previous.isEmpty()) {
            m_hotkey->registerShortcut(previous, nullptr);
        }
        return false;
    }

    if (m_settings) {
        const QJsonValue previousValue = m_settings->value(QStringLiteral("globalHotkey"));
        m_settings->setValue(QStringLiteral("globalHotkey"),
                             sequence.toString(QKeySequence::PortableText));
        if (!m_settings->save(error)) {
            m_settings->setValue(QStringLiteral("globalHotkey"), previousValue);
            if (previous.isEmpty()) {
                m_hotkey->unregisterShortcut();
            } else {
                m_hotkey->registerShortcut(previous, nullptr);
            }
            return false;
        }
    }
    m_sequence = sequence;
    emit shortcutChanged();
    return true;
}

} // namespace commands
} // namespace miaolan
