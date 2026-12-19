#pragma once

#include <QObject>
#include <QStringList>

namespace miaolan {
namespace services {
class SettingsStore;
}
namespace commands {

class CommandRegistry;

// 右键菜单自定义：管理"附加到文件右键菜单"的命令 ID 列表，持久化到 settings.json 的
// "contextMenu" 键。默认含「通过廉勤通发送」，可在设置中移除或追加其他已注册命令。
// 仅保留已注册命令、去重；列表变化发 contextMenuChanged 供右键菜单重建。
class ContextMenuController : public QObject
{
    Q_OBJECT

public:
    ContextMenuController(CommandRegistry *registry, services::SettingsStore *settings,
                          QObject *parent = nullptr);

    static QStringList defaultItems();

    void load();
    CommandRegistry *registry() const { return m_registry; }
    QStringList items() const { return m_items; }
    bool isEnabled(const QString &id) const { return m_items.contains(id); }

    bool setItems(const QStringList &raw, QString *error = nullptr);
    void reset();

signals:
    void contextMenuChanged();

private:
    QStringList normalize(const QStringList &raw) const;
    bool applyAndPersist(const QStringList &next, QString *error);

    CommandRegistry *m_registry = nullptr;
    services::SettingsStore *m_settings = nullptr;
    QStringList m_items;
};

} // namespace commands
} // namespace miaolan
