#include "services/rename/RenamePlan.h"

#include "services/rename/RenameTemplate.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>

namespace miaolan {
namespace services {
namespace {

bool validateNewName(const QString &name, QString *error)
{
    if (name.isEmpty()) {
        *error = QStringLiteral("名称为空");
        return false;
    }
    if (name == QStringLiteral(".") || name == QStringLiteral("..")
        || name.contains(QLatin1Char('/'))) {
        *error = QStringLiteral("名称包含非法字符");
        return false;
    }
    if (name.toUtf8().size() > 255) {
        *error = QStringLiteral("名称过长（超过 255 字节）");
        return false;
    }
    return true;
}

} // namespace

domain::RenamePlan buildRenamePlan(const QStringList &names, const QStringList &existingNames,
                                   const domain::RenameRule &rule, const QString &dateStamp)
{
    domain::RenamePlan plan;
    QRegularExpression regex;
    const bool applyRegex = rule.useRegex && !rule.regexPattern.isEmpty();
    if (applyRegex) {
        regex = QRegularExpression(
            rule.regexPattern,
            rule.regexCaseInsensitive ? QRegularExpression::CaseInsensitiveOption
                                      : QRegularExpression::NoPatternOption);
        if (!regex.isValid()) {
            plan.ruleError = QStringLiteral("正则表达式无效：%1").arg(regex.errorString());
            return plan;
        }
    }

    const QSet<QString> inputSet = [&names]() {
        QSet<QString> set;
        for (const QString &name : names) {
            set.insert(name);
        }
        return set;
    }();
    const QSet<QString> existingSet = [&existingNames]() {
        QSet<QString> set;
        for (const QString &name : existingNames) {
            set.insert(name);
        }
        return set;
    }();

    for (int index = 0; index < names.size(); ++index) {
        const QString &oldName = names.at(index);
        domain::RenameItem item;
        item.oldName = oldName;
        item.newName = oldName;

        QString base;
        QString extension;
        splitFileName(oldName, &base, &extension);
        if (applyRegex) {
            base.replace(regex, rule.regexReplacement);
        }
        const int number = rule.startNumber + index * (rule.step > 0 ? rule.step : 1);
        if (rule.nameTemplate.trimmed().isEmpty()) {
            item.newName = base + extension;
        } else {
            item.newName =
                expandRenameTemplate(rule.nameTemplate, base, extension, number, dateStamp);
        }
        QString error;
        if (!validateNewName(item.newName, &error)) {
            item.error = error;
        } else {
            item.changed = item.newName != oldName;
        }
        plan.items.append(item);
    }

    for (domain::RenameItem &item : plan.items) {
        if (!item.changed || !item.error.isEmpty()) {
            continue;
        }
        if (existingSet.contains(item.newName) && !inputSet.contains(item.newName)) {
            item.error = QStringLiteral("目标已存在：%1").arg(item.newName);
        }
    }

    QHash<QString, int> finalCounts;
    for (const domain::RenameItem &item : plan.items) {
        if (!item.error.isEmpty()) {
            continue;
        }
        const QString finalName = item.changed ? item.newName : item.oldName;
        finalCounts.insert(finalName, finalCounts.value(finalName) + 1);
    }
    for (domain::RenameItem &item : plan.items) {
        if (!item.error.isEmpty() || !item.changed) {
            continue;
        }
        if (finalCounts.value(item.newName) > 1) {
            item.error = QStringLiteral("目标名称冲突：%1").arg(item.newName);
        }
    }
    return plan;
}

} // namespace services
} // namespace miaolan
