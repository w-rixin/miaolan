#pragma once

#include <QKeySequence>
#include <QObject>
#include <QString>

namespace miaolan {
namespace platform {
class GlobalHotkey;
}
namespace services {
class SettingsStore;
}

namespace commands {

// 全局热键控制：校验并注册组合键、持久化到 settings.json 的 "globalHotkey" 键
// （PortableText，空 = 禁用），注册失败或写盘失败时恢复原热键与原配置。
class GlobalHotkeyController : public QObject
{
    Q_OBJECT

public:
    GlobalHotkeyController(platform::GlobalHotkey *hotkey, services::SettingsStore *settings,
                           QObject *parent = nullptr);

    // 从设置载入并尝试注册（配置合法但暂时不可注册时保留配置文本，仅不激活）。
    void load();

    QKeySequence currentSequence() const { return m_sequence; }
    QString shortcutText() const;
    bool isActive() const;

    // 设置全局热键；空序列等同禁用。失败时保持原状态并给出中文错误。
    bool setShortcut(const QKeySequence &sequence, QString *error = nullptr);
    bool clearShortcut(QString *error = nullptr);

signals:
    void shortcutChanged();
    void activated();

private:
    bool applyAndPersist(const QKeySequence &sequence, QString *error);

    platform::GlobalHotkey *m_hotkey = nullptr;
    services::SettingsStore *m_settings = nullptr;
    QKeySequence m_sequence; // 当前配置的快捷键（空 = 禁用）
};

} // namespace commands
} // namespace miaolan
