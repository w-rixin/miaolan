#include "commands/ToolbarController.h"

#include "commands/CommandRegistry.h"
#include "services/settings/SettingsStore.h"

#include <QJsonArray>
#include <QJsonValue>

namespace miaolan {
namespace commands {

ToolbarController::ToolbarController(CommandRegistry *registry,
                                     services::SettingsStore *settings, QObject *parent)
    : QObject(parent),
      m_registry(registry),
      m_settings(settings)
{
}

QStringList ToolbarController::defaultItems()
{
    return QStringList{
        QStringLiteral("nav.back"),      QStringLiteral("nav.forward"),
        QStringLiteral("nav.up"),        QStringLiteral("nav.refresh"),
        separator(),                     QStringLiteral("nav.new_tab"),
        QStringLiteral("app.find"),      QStringLiteral("tools.open_terminal"),
        separator(),                     QStringLiteral("pane.toggle_dual"),
        QStringLiteral("view.toggle_hidden")};
}

QStringList ToolbarController::normalize(const QStringList &raw) const
{
    QStringList result;
    for (const QString &item : raw) {
        if (item == separator()) {
            if (!result.isEmpty() && result.last() != separator()) {
                result.append(separator());
            }
            continue;
        }
        if (!m_registry || !m_registry->hasCommand(item) || result.contains(item)) {
            continue;
        }
        result.append(item);
    }
    while (!result.isEmpty() && result.last() == separator()) {
        result.removeLast();
    }
    return result;
}

void ToolbarController::load()
{
    QStringList loaded;
    bool trusted = false;
    if (m_settings) {
        const QJsonValue value = m_settings->value(QStringLiteral("toolbar"));
        if (value.isArray()) {
            const QJsonArray array = value.toArray();
            if (array.isEmpty()) {
                trusted = true; // 显式空数组表示用户清空工具栏
            } else {
                QStringList raw;
                for (const QJsonValue &entry : array) {
                    if (entry.isString()) {
                        raw.append(entry.toString());
                    }
                }
                loaded = normalize(raw);
                // 非空配置却没有任何有效项：视为损坏，回退默认项。
                trusted = !loaded.isEmpty();
            }
        }
    }
    if (!trusted) {
        loaded = normalize(defaultItems());
    }
    if (loaded != m_items) {
        m_items = loaded;
        emit toolbarChanged();
    }
}

bool ToolbarController::applyAndPersist(const QStringList &next, QString *error)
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
    m_settings->setValue(QStringLiteral("toolbar"), QJsonArray::fromStringList(m_items));
    if (!m_settings->save(error)) {
        m_items = previous;
        syncSettingsRoot();
        return false;
    }
    emit toolbarChanged();
    return true;
}

void ToolbarController::syncSettingsRoot()
{
    if (m_settings) {
        m_settings->setValue(QStringLiteral("toolbar"), QJsonArray::fromStringList(m_items));
    }
}

bool ToolbarController::addItem(const QString &id, QString *error)
{
    if (!m_registry || !m_registry->hasCommand(id)) {
        if (error) {
            *error = tr("未知命令：%1").arg(id);
        }
        return false;
    }
    if (m_items.contains(id)) {
        if (error) {
            *error = tr("该命令已在工具栏中：%1").arg(m_registry->title(id));
        }
        return false;
    }
    QStringList next = m_items;
    if (!next.isEmpty() && next.last() == separator()) {
        next.removeLast();
    }
    next.append(id);
    return applyAndPersist(next, error);
}

bool ToolbarController::addSeparator(QString *error)
{
    if (m_items.isEmpty() || m_items.last() == separator()) {
        return true; // 首项与相邻分隔线无意义，静默忽略
    }
    QStringList next = m_items;
    next.append(separator());
    return applyAndPersist(next, error);
}

bool ToolbarController::removeAt(int index, QString *error)
{
    if (index < 0 || index >= m_items.size()) {
        if (error) {
            *error = tr("无效的工具栏位置：%1").arg(index);
        }
        return false;
    }
    QStringList next = m_items;
    next.removeAt(index);
    return applyAndPersist(normalize(next), error);
}

bool ToolbarController::moveItem(int index, int delta, QString *error)
{
    const int target = index + delta;
    if (index < 0 || index >= m_items.size() || target < 0 || target >= m_items.size()) {
        if (error) {
            *error = tr("无法移动工具栏项：位置越界");
        }
        return false;
    }
    if (delta == 0) {
        return true;
    }
    QStringList next = m_items;
    const QString moved = next.takeAt(index);
    next.insert(target, moved);
    return applyAndPersist(normalize(next), error);
}

bool ToolbarController::reset(QString *error)
{
    return applyAndPersist(normalize(defaultItems()), error);
}

bool ToolbarController::setItems(const QStringList &raw, QString *error)
{
    QStringList next = normalize(raw);
    if (next.isEmpty() && !raw.isEmpty()) {
        // 输入全部无效时回退默认项，避免工具栏意外清空。
        next = normalize(defaultItems());
    }
    return applyAndPersist(next, error);
}

} // namespace commands
} // namespace miaolan
