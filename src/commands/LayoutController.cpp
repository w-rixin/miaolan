#include "commands/LayoutController.h"

#include "commands/WorkspaceController.h"
#include "services/settings/SettingsStore.h"

#include <QJsonValue>

namespace miaolan {
namespace commands {

LayoutController::LayoutController(WorkspaceController *workspace,
                                   services::SettingsStore *settings, QObject *parent)
    : QObject(parent),
      m_workspace(workspace),
      m_settings(settings)
{
}

QString LayoutController::normalizeName(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > kMaxNameLength) {
        return QString();
    }
    for (const QChar ch : trimmed) {
        if (ch.unicode() < 0x20 || ch.unicode() == 0x7f) {
            return QString();
        }
    }
    return trimmed;
}

void LayoutController::load()
{
    QJsonObject loaded;
    if (m_settings) {
        const QJsonValue value = m_settings->value(QStringLiteral("layouts"));
        if (value.isObject()) {
            const QJsonObject object = value.toObject();
            const QStringList keys = object.keys();
            for (const QString &rawKey : keys) {
                const QJsonValue entry = object.value(rawKey);
                if (!entry.isObject()) {
                    continue;
                }
                const domain::LayoutConfig config =
                    domain::LayoutConfig::fromJson(entry.toObject());
                if (!config.hasPaneLayout()) {
                    continue; // 损坏项：无法恢复任何标签
                }
                const QString name = normalizeName(rawKey);
                if (name.isEmpty() || loaded.contains(name)) {
                    continue;
                }
                loaded.insert(name, config.toJson());
            }
        }
    }
    if (loaded != m_layouts) {
        m_layouts = loaded;
        emit layoutsChanged();
    }
}

QStringList LayoutController::names() const
{
    QStringList result = m_layouts.keys();
    result.sort();
    return result;
}

bool LayoutController::contains(const QString &name) const
{
    return !normalizeName(name).isEmpty() && m_layouts.contains(normalizeName(name));
}

domain::LayoutConfig LayoutController::layoutFor(const QString &name) const
{
    const QString key = normalizeName(name);
    if (key.isEmpty() || !m_layouts.contains(key)) {
        return domain::LayoutConfig();
    }
    return domain::LayoutConfig::fromJson(m_layouts.value(key).toObject());
}

bool LayoutController::persist(const QJsonObject &next, QString *error)
{
    if (!m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    const QJsonObject previous = m_layouts;
    m_layouts = next;
    m_settings->setValue(QStringLiteral("layouts"), m_layouts);
    if (!m_settings->save(error)) {
        m_layouts = previous;
        m_settings->setValue(QStringLiteral("layouts"), m_layouts);
        return false;
    }
    emit layoutsChanged();
    return true;
}

bool LayoutController::saveCurrent(const QString &name, bool replace, QString *error)
{
    const QString key = normalizeName(name);
    if (key.isEmpty()) {
        if (error) {
            *error = tr("布局名称不能为空，且不超过 %1 个字符").arg(kMaxNameLength);
        }
        return false;
    }
    if (!m_workspace) {
        if (error) {
            *error = tr("工作区不可用");
        }
        return false;
    }
    const domain::LayoutConfig config = m_workspace->layout();
    return save(key, config, replace, error);
}

bool LayoutController::save(const QString &name, const domain::LayoutConfig &config,
                            bool replace, QString *error)
{
    const QString key = normalizeName(name);
    if (key.isEmpty()) {
        if (error) {
            *error = tr("布局名称不能为空，且不超过 %1 个字符").arg(kMaxNameLength);
        }
        return false;
    }
    if (!config.hasPaneLayout()) {
        if (error) {
            *error = tr("布局不包含可恢复的标签页");
        }
        return false;
    }
    if (m_layouts.contains(key) && !replace) {
        if (error) {
            *error = tr("已存在同名布局：%1").arg(key);
        }
        return false;
    }
    QJsonObject next = m_layouts;
    next.insert(key, config.toJson());
    return persist(next, error);
}

bool LayoutController::apply(const QString &name, QString *error)
{
    const QString key = normalizeName(name);
    if (key.isEmpty() || !m_layouts.contains(key)) {
        if (error) {
            *error = tr("布局不存在：%1").arg(name);
        }
        return false;
    }
    if (!m_workspace) {
        if (error) {
            *error = tr("工作区不可用");
        }
        return false;
    }
    const domain::LayoutConfig config = layoutFor(key);
    if (!config.hasPaneLayout()) {
        if (error) {
            *error = tr("布局已损坏，无法恢复：%1").arg(key);
        }
        return false;
    }
    m_workspace->applyLayout(config);
    return true;
}

bool LayoutController::remove(const QString &name, QString *error)
{
    const QString key = normalizeName(name);
    if (key.isEmpty() || !m_layouts.contains(key)) {
        if (error) {
            *error = tr("布局不存在：%1").arg(name);
        }
        return false;
    }
    QJsonObject next = m_layouts;
    next.remove(key);
    return persist(next, error);
}

bool LayoutController::rename(const QString &oldName, const QString &newName, QString *error)
{
    const QString oldKey = normalizeName(oldName);
    const QString newKey = normalizeName(newName);
    if (oldKey.isEmpty() || !m_layouts.contains(oldKey)) {
        if (error) {
            *error = tr("布局不存在：%1").arg(oldName);
        }
        return false;
    }
    if (newKey.isEmpty()) {
        if (error) {
            *error = tr("布局名称不能为空，且不超过 %1 个字符").arg(kMaxNameLength);
        }
        return false;
    }
    if (oldKey == newKey) {
        return true;
    }
    if (m_layouts.contains(newKey)) {
        if (error) {
            *error = tr("已存在同名布局：%1").arg(newKey);
        }
        return false;
    }
    QJsonObject next = m_layouts;
    const QJsonValue value = next.value(oldKey);
    next.remove(oldKey);
    next.insert(newKey, value);
    return persist(next, error);
}

} // namespace commands
} // namespace miaolan
