#pragma once

#include "domain/FileTypeRule.h"

#include <QList>
#include <QObject>
#include <QString>

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

// 自定义文件类型管理：增删改、校验、持久化到 settings.json 的 "fileTypes" 键，
// 并把生效规则同步给 domain（分类、类型描述、图标与行颜色），同时按规则中的命令打开文件。
class FileTypeController : public QObject
{
    Q_OBJECT

public:
    static constexpr int kMaxRules = 200;

    explicit FileTypeController(services::SettingsStore *settings, QObject *parent = nullptr);

    // 从设置载入规则（忽略非法项与重复扩展名，超出上限截断），并应用到进程内生效表。
    void load();

    QList<domain::FileTypeRule> rules() const { return m_rules; }
    bool containsSuffix(const QString &suffix) const;
    // 未找到时返回无效规则（suffix 为空）。
    domain::FileTypeRule ruleForSuffix(const QString &suffix) const;
    domain::FileTypeRule ruleForName(const QString &fileName) const;

    // 新增规则（同扩展名已存在时拒绝）。
    bool addRule(const domain::FileTypeRule &rule, QString *error = nullptr);
    // 按 originalSuffix 定位并替换；允许同时修改扩展名（不得与其他规则冲突）。
    bool updateRule(const QString &originalSuffix, const domain::FileTypeRule &rule,
                    QString *error = nullptr);
    bool removeRule(const QString &suffix, QString *error = nullptr);
    // 清空全部自定义规则（恢复内置分类）。
    bool clearRules(QString *error = nullptr);

    // 若 path 的文件名命中带打开命令的规则，则按参数模板启动外部程序：
    // handled 表示是否命中自定义规则；返回是否成功（未命中返回 true 且 handled=false）。
    bool openCustom(const QString &path, bool *handled, QString *error = nullptr) const;

signals:
    void rulesChanged();

private:
    int indexOf(const QString &suffix) const;
    bool persist(const QList<domain::FileTypeRule> &next, QString *error);

    services::SettingsStore *m_settings = nullptr;
    QList<domain::FileTypeRule> m_rules;
};

} // namespace commands
} // namespace miaolan
