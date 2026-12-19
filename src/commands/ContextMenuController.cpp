#include "commands/ContextMenuController.h"

#include "commands/CommandRegistry.h"
#include "services/settings/SettingsStore.h"

#include <QJsonArray>
#include <QJsonValue>

namespace miaolan {
namespace commands {

ContextMenuController::ContextMenuController(CommandRegistry *registry,
                                             services::SettingsStore *settings, QObject *parent)
    : QObject(parent),
      m_registry(registry),
      m_settings(settings)
{
}

QStringList ContextMenuController::defaultItems()
{
    return QStringList{QStringLiteral("file.send_via_lanchat")};
}

QStringList ContextMenuController::normalize(const QStringList &raw) const
{
    QStringList result;
    for (const QString &id : raw) {
        if (!m_registry || !m_registry->hasCommand(id) || result.contains(id)) {
            continue;
        }
        result.append(id);
    }
    return result;
}

void ContextMenuController::load()
{
    QStringList loaded;
    bool trusted = false;
    if (m_settings) {
        const QJsonValue value = m_settings->value(QStringLiteral("contextMenu"));
        if (value.isArray()) {
            const QJsonArray array = value.toArray();
            // 显式空数组表示用户清空了附加右键项，是有效配置。
            QStringList raw;
            for (const QJsonValue &entry : array) {
                if (entry.isString()) {
                    raw.append(entry.toString());
                }
            }
            loaded = normalize(raw);
            trusted = true;
        }
    }
    if (!trusted) {
        loaded = normalize(defaultItems());
    }
    if (loaded != m_items) {
        m_items = loaded;
        emit contextMenuChanged();
    }
}

bool ContextMenuController::applyAndPersist(const QStringList &next, QString *error)
{
    if (next == m_items) {
        return true;
    }
    if (!m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    const QStringList previous = m_items;
    m_items = next;
    m_settings->setValue(QStringLiteral("contextMenu"), QJsonArray::fromStringList(m_items));
    if (!m_settings->save(error)) {
        m_items = previous;
        m_settings->setValue(QStringLiteral("contextMenu"), QJsonArray::fromStringList(m_items));
        return false;
    }
    emit contextMenuChanged();
    return true;
}

bool ContextMenuController::setItems(const QStringList &raw, QString *error)
{
    return applyAndPersist(normalize(raw), error);
}

void ContextMenuController::reset()
{
    applyAndPersist(normalize(defaultItems()), nullptr);
}

} // namespace commands
} // namespace miaolan
