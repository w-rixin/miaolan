#include "domain/SyncPlan.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QVariant>

namespace miaolan {
namespace domain {
namespace {

const char *const kPlanFormat = "miaolan-sync-plan";
constexpr int kPlanVersion = 1;
constexpr int kMaxPlanActions = 100000;
constexpr qint64 kMaxToleranceSecs = 366 * 24 * 3600;

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

} // namespace

QJsonObject syncPlanToJson(const SyncPlan &plan)
{
    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(kPlanFormat));
    root.insert(QStringLiteral("formatVersion"), kPlanVersion);
    root.insert(QStringLiteral("leftRoot"), plan.leftRoot);
    root.insert(QStringLiteral("rightRoot"), plan.rightRoot);

    QJsonObject options;
    options.insert(QStringLiteral("recursive"), plan.options.recursive);
    options.insert(QStringLiteral("includeHidden"), plan.options.includeHidden);
    options.insert(QStringLiteral("timeToleranceSecs"), plan.options.timeToleranceSecs);
    root.insert(QStringLiteral("options"), options);

    QJsonArray actions;
    for (auto it = plan.actions.constBegin(); it != plan.actions.constEnd(); ++it) {
        if (it.value() == SyncAction::None) {
            continue;
        }
        QJsonObject item;
        item.insert(QStringLiteral("path"), it.key());
        item.insert(QStringLiteral("action"), QString::fromLatin1(syncActionKey(it.value())));
        actions.append(item);
    }
    root.insert(QStringLiteral("actions"), actions);
    return root;
}

bool syncPlanFromJson(const QJsonObject &object, SyncPlan *plan, QString *error)
{
    if (!plan) {
        return fail(error, QStringLiteral("同步计划输出参数为空"));
    }
    if (object.value(QStringLiteral("format")).toString() != QLatin1String(kPlanFormat)) {
        return fail(error, QStringLiteral("不是秒览同步计划文件"));
    }
    const QJsonValue versionValue = object.value(QStringLiteral("formatVersion"));
    if (!versionValue.isDouble()) {
        return fail(error, QStringLiteral("同步计划缺少版本号"));
    }
    const int version = versionValue.toInt();
    if (version != kPlanVersion) {
        return fail(error, QStringLiteral("不支持的同步计划版本：%1").arg(version));
    }

    const QJsonValue leftValue = object.value(QStringLiteral("leftRoot"));
    const QJsonValue rightValue = object.value(QStringLiteral("rightRoot"));
    if (!leftValue.isString() || !rightValue.isString()) {
        return fail(error, QStringLiteral("同步计划缺少左右目录"));
    }
    const QString leftRoot = leftValue.toString();
    const QString rightRoot = rightValue.toString();
    if (leftRoot.isEmpty() || rightRoot.isEmpty()) {
        return fail(error, QStringLiteral("同步计划的左右目录不能为空"));
    }

    const QJsonValue optionsValue = object.value(QStringLiteral("options"));
    if (!optionsValue.isObject()) {
        return fail(error, QStringLiteral("同步计划缺少比较选项"));
    }
    const QJsonObject optionsObject = optionsValue.toObject();
    SyncOptions options;
    const QJsonValue recursiveValue = optionsObject.value(QStringLiteral("recursive"));
    const QJsonValue hiddenValue = optionsObject.value(QStringLiteral("includeHidden"));
    const QJsonValue toleranceValue = optionsObject.value(QStringLiteral("timeToleranceSecs"));
    if (!recursiveValue.isBool() || !hiddenValue.isBool() || !toleranceValue.isDouble()) {
        return fail(error, QStringLiteral("同步计划比较选项格式错误"));
    }
    const qint64 tolerance = toleranceValue.toVariant().toLongLong();
    if (tolerance < 0 || tolerance > kMaxToleranceSecs) {
        return fail(error, QStringLiteral("同步计划的时间容差超出范围"));
    }
    options.recursive = recursiveValue.toBool();
    options.includeHidden = hiddenValue.toBool();
    options.timeToleranceSecs = tolerance;

    const QJsonValue actionsValue = object.value(QStringLiteral("actions"));
    if (!actionsValue.isArray()) {
        return fail(error, QStringLiteral("同步计划缺少动作列表"));
    }
    const QJsonArray actions = actionsValue.toArray();
    if (actions.size() > kMaxPlanActions) {
        return fail(error, QStringLiteral("同步计划动作数量过多"));
    }

    QHash<QString, SyncAction> parsedActions;
    for (const QJsonValue &value : actions) {
        if (!value.isObject()) {
            return fail(error, QStringLiteral("同步计划动作项格式错误"));
        }
        const QJsonObject item = value.toObject();
        const QJsonValue pathValue = item.value(QStringLiteral("path"));
        const QJsonValue actionValue = item.value(QStringLiteral("action"));
        if (!pathValue.isString() || !actionValue.isString()) {
            return fail(error, QStringLiteral("同步计划动作项缺少路径或动作"));
        }
        const QString path = pathValue.toString();
        if (!isSafeSyncRelativePath(path)) {
            return fail(error, QStringLiteral("同步计划包含非法路径：%1").arg(path));
        }
        SyncAction action = SyncAction::None;
        if (!syncActionFromKey(actionValue.toString(), &action)) {
            return fail(error, QStringLiteral("同步计划包含未知动作：%1").arg(actionValue.toString()));
        }
        if (action != SyncAction::None) {
            parsedActions.insert(path, action);
        }
    }

    plan->leftRoot = leftRoot;
    plan->rightRoot = rightRoot;
    plan->options = options;
    plan->actions = parsedActions;
    if (error) {
        error->clear();
    }
    return true;
}

} // namespace domain
} // namespace miaolan
