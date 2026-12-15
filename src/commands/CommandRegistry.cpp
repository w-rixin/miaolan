#include "commands/CommandRegistry.h"

#include <QDebug>

namespace miaolan {
namespace commands {

CommandRegistry::CommandRegistry(QObject *parent)
    : QObject(parent)
{
}

void CommandRegistry::registerCommand(const QString &id, const QString &title, Handler handler)
{
    Entry entry;
    entry.title = title;
    entry.handler = std::move(handler);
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

} // namespace commands
} // namespace miaolan
