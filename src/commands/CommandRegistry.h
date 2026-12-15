#pragma once

#include <QHash>
#include <QObject>
#include <QString>

#include <functional>

namespace miaolan {
namespace commands {

// 命令总线（M1 最小可用）：所有全局动作以「命令 ID + 回调」注册，
// 菜单/工具栏/快捷键只绑定 ID，不直接写业务。
class CommandRegistry : public QObject
{
    Q_OBJECT

public:
    using Handler = std::function<void()>;

    explicit CommandRegistry(QObject *parent = nullptr);

    void registerCommand(const QString &id, const QString &title, Handler handler);
    bool hasCommand(const QString &id) const;
    QString title(const QString &id) const;
    bool execute(const QString &id) const;

private:
    struct Entry {
        QString title;
        Handler handler;
    };
    QHash<QString, Entry> m_commands;
};

} // namespace commands
} // namespace miaolan
