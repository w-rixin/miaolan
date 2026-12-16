#pragma once

#include "domain/SyncModels.h"

#include <QList>
#include <QObject>
#include <QString>

namespace miaolan {
namespace services {
class OperationEngine;
}

namespace commands {

// 双栏同步控制器：校验左右目录 → 后台比较（同步调用比较服务）→ 维护每个条目的动作 →
// 生成并执行操作队列任务、保存/导入同步计划。同步只执行用户勾选的动作（默认建议动作可重置）。
class SyncController : public QObject
{
    Q_OBJECT

public:
    explicit SyncController(services::OperationEngine *engine, QObject *parent = nullptr);

    bool compare(const QString &leftRoot, const QString &rightRoot,
                 const domain::SyncOptions &options, QString *error = nullptr);
    void clear();
    bool hasResult() const { return m_hasResult; }
    QString leftRoot() const { return m_leftRoot; }
    QString rightRoot() const { return m_rightRoot; }
    domain::SyncOptions options() const { return m_options; }
    const QList<domain::SyncEntry> &entries() const { return m_entries; }

    bool setAction(const QString &relativePath, domain::SyncAction action,
                   QString *error = nullptr);
    void applyDefaultActions();
    void clearActions();
    int actionableCount() const;

    // 把勾选的动作加入操作引擎队列；返回入队任务数，失败返回 -1 并写中文错误。
    int execute(QString *error = nullptr);

    // 计划文件：JSON，格式 miaolan-sync-plan v1；导入时重新比较并只套用仍适用的动作。
    bool exportPlan(const QString &filePath, QString *error = nullptr) const;
    bool importPlan(const QString &filePath, QString *error = nullptr);

signals:
    void compareChanged();
    void actionsChanged();

private:
    int indexOf(const QString &relativePath) const;
    bool validateRoots(const QString &leftRoot, const QString &rightRoot, QString *error) const;
    static QString parentRelative(const QString &relativePath);

    services::OperationEngine *m_engine = nullptr;
    QString m_leftRoot;
    QString m_rightRoot;
    domain::SyncOptions m_options;
    QList<domain::SyncEntry> m_entries;
    bool m_hasResult = false;
};

} // namespace commands
} // namespace miaolan
