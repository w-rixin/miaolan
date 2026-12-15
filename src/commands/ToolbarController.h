#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

class CommandRegistry;

// 工具栏定制：有序命令 ID 列表（"|" 为分隔线），默认项由 defaultItems() 给出，
// 用户修改持久化到 settings.json 的 "toolbar" 键。列表始终经规范化：
// 仅保留已注册命令、去重、折叠相邻分隔线并去掉首尾分隔线。
class ToolbarController : public QObject
{
    Q_OBJECT

public:
    ToolbarController(CommandRegistry *registry, services::SettingsStore *settings,
                      QObject *parent = nullptr);

    static QString separator() { return QStringLiteral("|"); }
    static QStringList defaultItems();

    // 从设置载入工具栏（未配置或配置失效时回退默认项）。
    void load();

    CommandRegistry *registry() const { return m_registry; }
    QStringList items() const { return m_items; }

    bool addItem(const QString &id, QString *error = nullptr);
    bool addSeparator(QString *error = nullptr);
    bool removeAt(int index, QString *error = nullptr);
    bool moveItem(int index, int delta, QString *error = nullptr);
    bool reset(QString *error = nullptr);
    bool setItems(const QStringList &raw, QString *error = nullptr);

signals:
    void toolbarChanged();

private:
    QStringList normalize(const QStringList &raw) const;
    bool applyAndPersist(const QStringList &next, QString *error);
    void syncSettingsRoot();

    CommandRegistry *m_registry = nullptr;
    services::SettingsStore *m_settings = nullptr;
    QStringList m_items;
};

} // namespace commands
} // namespace miaolan
