#pragma once

#include "domain/SyncModels.h"

#include <QHash>
#include <QJsonObject>
#include <QString>

namespace miaolan {
namespace domain {

// 可保存/载入的同步计划：记录左右根目录、比较选项与各相对路径的勾选动作。
struct SyncPlan {
    QString leftRoot;
    QString rightRoot;
    SyncOptions options;
    QHash<QString, SyncAction> actions; // 仅保存非 None 的动作
};

QJsonObject syncPlanToJson(const SyncPlan &plan);

// 解析并校验同步计划；格式不匹配、版本过高、字段类型或取值非法时返回 false 并填写中文错误。
bool syncPlanFromJson(const QJsonObject &object, SyncPlan *plan, QString *error = nullptr);

} // namespace domain
} // namespace miaolan
