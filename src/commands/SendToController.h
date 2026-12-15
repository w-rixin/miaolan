#pragma once

#include "domain/SendToTarget.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

// 「发送到」目标管理：增删改、校验、持久化到 settings.json 的 "sendTo" 键，
// 并负责按参数模板启动外部程序（QProcess::startDetached）。
class SendToController : public QObject
{
    Q_OBJECT

public:
    static constexpr int kMaxTargets = 50;

    explicit SendToController(services::SettingsStore *settings, QObject *parent = nullptr);

    // 从设置载入目标（忽略非法项与重复 id，超出上限截断）。
    void load();

    QList<domain::SendToTarget> targets() const { return m_targets; }
    bool contains(const QString &id) const;
    // 未找到时返回无效目标。
    domain::SendToTarget targetFor(const QString &id) const;

    // 新增目标；成功返回新 id（沿用传入的合法空闲 id，否则自动生成），失败返回空串。
    QString addTarget(const domain::SendToTarget &target, QString *error = nullptr);
    // 按 target.id 替换已有目标。
    bool updateTarget(const domain::SendToTarget &target, QString *error = nullptr);
    bool removeTarget(const QString &id, QString *error = nullptr);

    // 把 paths 交给目标程序处理：paths 为空时以 workingDir 作为唯一路径（发送当前目录）。
    // 返回是否成功启动；失败时给出中文错误。
    bool run(const QString &id, const QStringList &paths, const QString &workingDir,
             QString *error = nullptr);

signals:
    void targetsChanged();

private:
    int indexOf(const QString &id) const;
    bool validate(const domain::SendToTarget &target, const QString &ignoreId,
                  QString *error) const;
    bool persist(const QList<domain::SendToTarget> &next, QString *error);

    services::SettingsStore *m_settings = nullptr;
    QList<domain::SendToTarget> m_targets;
};

} // namespace commands
} // namespace miaolan
