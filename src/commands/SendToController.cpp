#include "commands/SendToController.h"

#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonValue>
#include <QProcess>
#include <QUuid>

namespace miaolan {
namespace commands {
namespace {

QJsonArray toJsonArray(const QList<domain::SendToTarget> &targets)
{
    QJsonArray array;
    for (const domain::SendToTarget &target : targets) {
        array.append(target.toJson());
    }
    return array;
}

} // namespace

SendToController::SendToController(services::SettingsStore *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
}

void SendToController::load()
{
    QList<domain::SendToTarget> loaded;
    if (m_settings) {
        const QJsonValue value = m_settings->value(QStringLiteral("sendTo"));
        if (value.isArray()) {
            const QJsonArray array = value.toArray();
            for (const QJsonValue &entry : array) {
                if (loaded.size() >= kMaxTargets) {
                    break;
                }
                if (!entry.isObject()) {
                    continue;
                }
                const domain::SendToTarget target =
                    domain::SendToTarget::fromJson(entry.toObject());
                if (!target.isValid()) {
                    continue;
                }
                bool duplicate = false;
                for (const domain::SendToTarget &existing : loaded) {
                    if (existing.id == target.id) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate) {
                    continue;
                }
                loaded.append(target);
            }
        }
    }
    if (loaded != m_targets) {
        m_targets = loaded;
        emit targetsChanged();
    }
}

int SendToController::indexOf(const QString &id) const
{
    const QString key = domain::normalizeSendToId(id);
    if (key.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < m_targets.size(); ++i) {
        if (m_targets.at(i).id == key) {
            return i;
        }
    }
    return -1;
}

bool SendToController::contains(const QString &id) const
{
    return indexOf(id) >= 0;
}

domain::SendToTarget SendToController::targetFor(const QString &id) const
{
    const int index = indexOf(id);
    return index >= 0 ? m_targets.at(index) : domain::SendToTarget();
}

bool SendToController::validate(const domain::SendToTarget &target, const QString &ignoreId,
                                QString *error) const
{
    const QString name = domain::normalizeSendToName(target.name);
    if (name.isEmpty()) {
        if (error) {
            *error = tr("名称不能为空，且不超过 %1 个字符").arg(domain::SendToTarget::kMaxNameLength);
        }
        return false;
    }
    if (!domain::isValidSendToCommand(target.command)) {
        if (error) {
            *error = tr("命令不能为空，且不超过 %1 个字符")
                         .arg(domain::SendToTarget::kMaxCommandLength);
        }
        return false;
    }
    if (target.arguments.size() > domain::SendToTarget::kMaxArguments) {
        if (error) {
            *error = tr("参数不能超过 %1 个").arg(domain::SendToTarget::kMaxArguments);
        }
        return false;
    }
    for (const QString &arg : target.arguments) {
        if (!domain::isValidSendToArgument(arg)) {
            if (error) {
                *error = tr("参数过长或包含非法字符");
            }
            return false;
        }
    }
    const QString ignore = domain::normalizeSendToId(ignoreId);
    for (const domain::SendToTarget &existing : m_targets) {
        if (existing.id != ignore && existing.name == name) {
            if (error) {
                *error = tr("已存在同名发送目标：%1").arg(name);
            }
            return false;
        }
    }
    return true;
}

bool SendToController::persist(const QList<domain::SendToTarget> &next, QString *error)
{
    if (!m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    const QList<domain::SendToTarget> previous = m_targets;
    const QJsonValue previousValue = m_settings->value(QStringLiteral("sendTo"));
    m_targets = next;
    m_settings->setValue(QStringLiteral("sendTo"), toJsonArray(m_targets));
    if (!m_settings->save(error)) {
        m_targets = previous;
        m_settings->setValue(QStringLiteral("sendTo"), previousValue);
        return false;
    }
    emit targetsChanged();
    return true;
}

QString SendToController::addTarget(const domain::SendToTarget &target, QString *error)
{
    if (m_targets.size() >= kMaxTargets) {
        if (error) {
            *error = tr("发送目标数量已达上限（%1）").arg(kMaxTargets);
        }
        return QString();
    }
    if (!validate(target, QString(), error)) {
        return QString();
    }
    domain::SendToTarget stored = target;
    stored.name = domain::normalizeSendToName(target.name);
    stored.command = target.command.trimmed();
    const QString requestedId = domain::normalizeSendToId(target.id);
    stored.id = requestedId.isEmpty() || contains(requestedId)
                    ? QUuid::createUuid().toString(QUuid::WithoutBraces)
                    : requestedId;

    QList<domain::SendToTarget> next = m_targets;
    next.append(stored);
    if (!persist(next, error)) {
        return QString();
    }
    return stored.id;
}

bool SendToController::updateTarget(const domain::SendToTarget &target, QString *error)
{
    const int index = indexOf(target.id);
    if (index < 0) {
        if (error) {
            *error = tr("发送目标不存在：%1").arg(target.name);
        }
        return false;
    }
    if (!validate(target, target.id, error)) {
        return false;
    }
    domain::SendToTarget stored = target;
    stored.id = m_targets.at(index).id;
    stored.name = domain::normalizeSendToName(target.name);
    stored.command = target.command.trimmed();

    QList<domain::SendToTarget> next = m_targets;
    next[index] = stored;
    return persist(next, error);
}

bool SendToController::removeTarget(const QString &id, QString *error)
{
    const int index = indexOf(id);
    if (index < 0) {
        if (error) {
            *error = tr("发送目标不存在：%1").arg(id);
        }
        return false;
    }
    QList<domain::SendToTarget> next = m_targets;
    next.removeAt(index);
    return persist(next, error);
}

bool SendToController::run(const QString &id, const QStringList &paths, const QString &workingDir,
                           QString *error)
{
    const int index = indexOf(id);
    if (index < 0) {
        if (error) {
            *error = tr("发送目标不存在：%1").arg(id);
        }
        return false;
    }
    const domain::SendToTarget target = m_targets.at(index);
    const QString dir = workingDir.trimmed();
    QStringList effective;
    for (const QString &path : paths) {
        if (!path.isEmpty()) {
            effective.append(path);
        }
    }
    if (effective.isEmpty()) {
        if (dir.isEmpty()) {
            if (error) {
                *error = tr("没有可发送的文件或目录");
            }
            return false;
        }
        effective.append(dir);
    }

    QString program = target.command;
    if (program.contains(QLatin1Char('/')) && !QDir::isAbsolutePath(program)) {
        const QString base = dir.isEmpty() ? QDir::currentPath() : dir;
        program = QDir(base).absoluteFilePath(program);
    }
    if (program.contains(QLatin1Char('/')) && !QFileInfo(program).isExecutable()) {
        if (error) {
            *error = tr("找不到可执行程序：%1").arg(target.command);
        }
        return false;
    }

    const QStringList args = domain::expandSendToArguments(target.arguments, effective, dir);
    if (!QProcess::startDetached(program, args, dir)) {
        if (error) {
            *error = tr("无法启动外部程序：%1").arg(target.command);
        }
        return false;
    }
    return true;
}

} // namespace commands
} // namespace miaolan
