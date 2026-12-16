#include "commands/FileTypeController.h"

#include "domain/SendToTarget.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonValue>
#include <QProcess>

namespace miaolan {
namespace commands {
namespace {

QJsonArray toJsonArray(const QList<domain::FileTypeRule> &rules)
{
    QJsonArray array;
    for (const domain::FileTypeRule &rule : rules) {
        array.append(rule.toJson());
    }
    return array;
}

} // namespace

FileTypeController::FileTypeController(services::SettingsStore *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
}

void FileTypeController::load()
{
    QList<domain::FileTypeRule> loaded;
    if (m_settings) {
        const QJsonValue value = m_settings->value(QStringLiteral("fileTypes"));
        if (value.isArray()) {
            const QJsonArray array = value.toArray();
            for (const QJsonValue &entry : array) {
                if (loaded.size() >= kMaxRules) {
                    break;
                }
                if (!entry.isObject()) {
                    continue;
                }
                const domain::FileTypeRule rule =
                    domain::FileTypeRule::fromJson(entry.toObject());
                if (rule.suffix.isEmpty()) {
                    continue;
                }
                bool duplicate = false;
                for (const domain::FileTypeRule &existing : loaded) {
                    if (existing.suffix == rule.suffix) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate) {
                    continue;
                }
                loaded.append(rule);
            }
        }
    }
    domain::setActiveFileTypeRules(loaded);
    if (loaded != m_rules) {
        m_rules = loaded;
        emit rulesChanged();
    }
}

int FileTypeController::indexOf(const QString &suffix) const
{
    const QString key = domain::normalizeFileTypeSuffix(suffix);
    if (key.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < m_rules.size(); ++i) {
        if (m_rules.at(i).suffix == key) {
            return i;
        }
    }
    return -1;
}

bool FileTypeController::containsSuffix(const QString &suffix) const
{
    return indexOf(suffix) >= 0;
}

domain::FileTypeRule FileTypeController::ruleForSuffix(const QString &suffix) const
{
    const int index = indexOf(suffix);
    return index >= 0 ? m_rules.at(index) : domain::FileTypeRule();
}

domain::FileTypeRule FileTypeController::ruleForName(const QString &fileName) const
{
    return ruleForSuffix(domain::fileSuffixOf(fileName));
}

bool FileTypeController::persist(const QList<domain::FileTypeRule> &next, QString *error)
{
    if (!m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    const QJsonValue previousValue = m_settings->value(QStringLiteral("fileTypes"));
    m_settings->setValue(QStringLiteral("fileTypes"), toJsonArray(next));
    if (!m_settings->save(error)) {
        m_settings->setValue(QStringLiteral("fileTypes"), previousValue);
        return false;
    }
    m_rules = next;
    domain::setActiveFileTypeRules(m_rules);
    emit rulesChanged();
    return true;
}

bool FileTypeController::addRule(const domain::FileTypeRule &rule, QString *error)
{
    if (m_rules.size() >= kMaxRules) {
        if (error) {
            *error = tr("自定义文件类型数量已达上限（%1）").arg(kMaxRules);
        }
        return false;
    }
    domain::FileTypeRule normalized;
    if (!domain::normalizeFileTypeRule(rule, &normalized, error)) {
        return false;
    }
    if (containsSuffix(normalized.suffix)) {
        if (error) {
            *error = tr("扩展名 %1 已存在规则").arg(normalized.suffix);
        }
        return false;
    }
    QList<domain::FileTypeRule> next = m_rules;
    next.append(normalized);
    return persist(next, error);
}

bool FileTypeController::updateRule(const QString &originalSuffix, const domain::FileTypeRule &rule,
                                    QString *error)
{
    const int index = indexOf(originalSuffix);
    if (index < 0) {
        if (error) {
            *error = tr("扩展名 %1 没有自定义规则").arg(originalSuffix);
        }
        return false;
    }
    domain::FileTypeRule normalized;
    if (!domain::normalizeFileTypeRule(rule, &normalized, error)) {
        return false;
    }
    for (int i = 0; i < m_rules.size(); ++i) {
        if (i != index && m_rules.at(i).suffix == normalized.suffix) {
            if (error) {
                *error = tr("扩展名 %1 已存在规则").arg(normalized.suffix);
            }
            return false;
        }
    }
    QList<domain::FileTypeRule> next = m_rules;
    next[index] = normalized;
    return persist(next, error);
}

bool FileTypeController::removeRule(const QString &suffix, QString *error)
{
    const int index = indexOf(suffix);
    if (index < 0) {
        if (error) {
            *error = tr("扩展名 %1 没有自定义规则").arg(suffix);
        }
        return false;
    }
    QList<domain::FileTypeRule> next = m_rules;
    next.removeAt(index);
    return persist(next, error);
}

bool FileTypeController::clearRules(QString *error)
{
    return persist(QList<domain::FileTypeRule>(), error);
}

bool FileTypeController::openCustom(const QString &path, bool *handled, QString *error) const
{
    if (handled) {
        *handled = false;
    }
    const QFileInfo info(path);
    const domain::FileTypeRule rule = ruleForName(info.fileName());
    if (rule.suffix.isEmpty() || rule.command.isEmpty()) {
        return true;
    }
    if (handled) {
        *handled = true;
    }
    if (rule.command.contains(QLatin1Char('/'))
        && !QFileInfo(rule.command).isExecutable()) {
        if (error) {
            *error = tr("找不到可执行程序：%1").arg(rule.command);
        }
        return false;
    }
    const QString dir = info.absolutePath();
    const QStringList args = domain::expandSendToArguments(rule.arguments, QStringList{path}, dir);
    if (!QProcess::startDetached(rule.command, args, dir)) {
        if (error) {
            *error = tr("无法启动外部程序：%1").arg(rule.command);
        }
        return false;
    }
    return true;
}

} // namespace commands
} // namespace miaolan
