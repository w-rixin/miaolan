#include "commands/CommandRegistry.h"

#include <QDebug>
#include <QJsonValue>

namespace miaolan {
namespace commands {
namespace {

bool isValidShortcut(const QKeySequence &sequence)
{
    if (sequence.isEmpty()) {
        return false;
    }
    for (int i = 0; i < sequence.count(); ++i) {
        if (sequence[i] == Qt::Key_unknown) {
            return false;
        }
    }
    return true;
}

} // namespace

CommandRegistry::CommandRegistry(QObject *parent)
    : QObject(parent)
{
}

void CommandRegistry::registerCommand(const QString &id, const QString &title, Handler handler,
                                      const QKeySequence &defaultShortcut)
{
    Entry entry;
    entry.title = title;
    entry.handler = std::move(handler);
    entry.defaultShortcut = defaultShortcut;
    if (!m_commands.contains(id)) {
        m_order.append(id);
    }
    m_commands.insert(id, entry);
}

bool CommandRegistry::hasCommand(const QString &id) const
{
    return m_commands.contains(id);
}

QString CommandRegistry::title(const QString &id) const
{
    const auto it = m_commands.constFind(id);
    return it == m_commands.constEnd() ? QString() : it.value().title;
}

bool CommandRegistry::execute(const QString &id) const
{
    const auto it = m_commands.constFind(id);
    if (it == m_commands.constEnd() || !it.value().handler) {
        qWarning().noquote() << QStringLiteral("[command] 未注册的命令：%1").arg(id);
        return false;
    }
    it.value().handler();
    return true;
}

QKeySequence CommandRegistry::defaultShortcut(const QString &id) const
{
    const auto it = m_commands.constFind(id);
    return it == m_commands.constEnd() ? QKeySequence() : it.value().defaultShortcut;
}

QKeySequence CommandRegistry::shortcut(const QString &id) const
{
    const auto overrideIt = m_overrides.constFind(id);
    if (overrideIt != m_overrides.constEnd()) {
        return overrideIt.value();
    }
    return defaultShortcut(id);
}

bool CommandRegistry::hasShortcutOverride(const QString &id) const
{
    return m_overrides.contains(id);
}

bool CommandRegistry::setShortcutOverride(const QString &id, const QKeySequence &sequence)
{
    if (!m_commands.contains(id)) {
        return false;
    }
    const bool hasOverride = m_overrides.contains(id);
    const QKeySequence current = shortcut(id);
    if (sequence == defaultShortcut(id)) {
        if (!hasOverride) {
            return false;
        }
        m_overrides.remove(id);
    } else {
        if (hasOverride && current == sequence) {
            return false;
        }
        m_overrides.insert(id, sequence);
    }
    emit shortcutsChanged(id);
    return true;
}

bool CommandRegistry::clearShortcutOverride(const QString &id)
{
    if (!m_overrides.remove(id)) {
        return false;
    }
    emit shortcutsChanged(id);
    return true;
}

void CommandRegistry::clearAllShortcutOverrides()
{
    const QStringList ids = m_overrides.keys();
    if (ids.isEmpty()) {
        return;
    }
    m_overrides.clear();
    for (const QString &id : ids) {
        emit shortcutsChanged(id);
    }
}

QString CommandRegistry::commandUsingShortcut(const QKeySequence &sequence,
                                              const QString &excludeId) const
{
    if (sequence.isEmpty()) {
        return QString();
    }
    for (const QString &id : m_order) {
        if (id != excludeId && shortcut(id) == sequence) {
            return id;
        }
    }
    return QString();
}

QJsonObject CommandRegistry::shortcutOverrides() const
{
    QJsonObject object;
    for (auto it = m_overrides.constBegin(); it != m_overrides.constEnd(); ++it) {
        object.insert(it.key(), it.value().toString(QKeySequence::PortableText));
    }
    return object;
}

QStringList CommandRegistry::applyShortcutOverrides(const QJsonObject &object)
{
    QStringList changed;
    const QStringList ids = object.keys();
    for (const QString &id : ids) {
        if (!m_commands.contains(id)) {
            continue;
        }
        const QJsonValue value = object.value(id);
        if (!value.isString()) {
            continue;
        }
        const QString text = value.toString();
        QKeySequence sequence;
        if (!text.isEmpty()) {
            sequence = QKeySequence::fromString(text, QKeySequence::PortableText);
            if (!isValidShortcut(sequence)) {
                continue; // 无法解析的值（未知键名等）直接忽略，按未配置处理
            }
        }
        if (setShortcutOverride(id, sequence)) {
            changed.append(id);
        }
    }
    return changed;
}

} // namespace commands
} // namespace miaolan
