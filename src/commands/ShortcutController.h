#pragma once

#include <QKeySequence>
#include <QObject>
#include <QString>

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

class CommandRegistry;

// 快捷键定制：默认快捷键随命令注册，用户覆盖持久化到 settings.json 的 "shortcuts" 键。
// 修改前校验冲突并写盘，写盘失败时回滚内存状态，避免界面与配置不一致。
class ShortcutController : public QObject
{
    Q_OBJECT

public:
    ShortcutController(CommandRegistry *registry, services::SettingsStore *settings,
                       QObject *parent = nullptr);

    // 从设置载入覆盖并应用到命令注册表（未配置视为无覆盖）。
    void load();

    CommandRegistry *registry() const { return m_registry; }

    // 设置快捷键（空序列表示显式取消该命令的快捷键）；冲突或写盘失败返回 false。
    bool setShortcut(const QString &id, const QKeySequence &sequence, QString *error = nullptr);
    // 恢复某命令的默认快捷键。
    bool resetShortcut(const QString &id, QString *error = nullptr);
    // 恢复全部命令的默认快捷键。
    bool resetAll(QString *error = nullptr);

private:
    bool persist(QString *error);
    void syncSettingsRoot();

    CommandRegistry *m_registry = nullptr;
    services::SettingsStore *m_settings = nullptr;
};

} // namespace commands
} // namespace miaolan
