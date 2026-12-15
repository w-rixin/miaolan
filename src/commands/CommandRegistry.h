#pragma once

#include <QHash>
#include <QJsonObject>
#include <QKeySequence>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace miaolan {
namespace commands {

// 命令总线（M1 最小可用）：所有全局动作以「命令 ID + 回调」注册，
// 菜单/工具栏/快捷键只绑定 ID，不直接写业务。
// 默认快捷键随命令注册；用户覆盖由 ShortcutController 持久化。
class CommandRegistry : public QObject
{
    Q_OBJECT

public:
    using Handler = std::function<void()>;

    explicit CommandRegistry(QObject *parent = nullptr);

    void registerCommand(const QString &id, const QString &title, Handler handler,
                         const QKeySequence &defaultShortcut = QKeySequence());
    bool hasCommand(const QString &id) const;
    QString title(const QString &id) const;
    // 按注册顺序返回全部命令 ID。
    QStringList commandIds() const { return m_order; }
    bool execute(const QString &id) const;

    QKeySequence defaultShortcut(const QString &id) const;
    // 生效快捷键：存在用户覆盖时取覆盖值（空序列表示显式取消），否则取默认值。
    QKeySequence shortcut(const QString &id) const;
    bool hasShortcutOverride(const QString &id) const;
    // 设置覆盖快捷键（空序列表示显式取消）；返回生效快捷键是否发生变化。
    bool setShortcutOverride(const QString &id, const QKeySequence &sequence);
    // 移除覆盖、恢复默认快捷键；返回是否发生变化。
    bool clearShortcutOverride(const QString &id);
    void clearAllShortcutOverrides();

    // 查找占用 sequence 的其他命令（排除 excludeId）；空序列或无人占用返回空串。
    QString commandUsingShortcut(const QKeySequence &sequence,
                                 const QString &excludeId = QString()) const;

    // 覆盖表序列化：{ "命令ID": "快捷键盘面文本" }，空串表示显式取消。
    QJsonObject shortcutOverrides() const;
    // 应用序列化结果：忽略未注册命令与无法解析的值；返回发生变化的命令 ID。
    QStringList applyShortcutOverrides(const QJsonObject &object);

signals:
    void shortcutsChanged(const QString &id);

private:
    struct Entry {
        QString title;
        Handler handler;
        QKeySequence defaultShortcut;
    };
    QHash<QString, Entry> m_commands;
    QStringList m_order;
    // 覆盖表：contains(id) 为真即存在用户覆盖（值为空序列表示显式取消快捷键）。
    QHash<QString, QKeySequence> m_overrides;
};

} // namespace commands
} // namespace miaolan
