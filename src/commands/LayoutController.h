#pragma once

#include "domain/LayoutConfig.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

class WorkspaceController;

// 命名布局：把当前工作区（双栏/活动面板/分栏比例/标签页/视图设置/预览）另存为命名项，
// 随时切换；持久化到 settings.json 的 "layouts" 键（名称 → LayoutConfig JSON）。
class LayoutController : public QObject
{
    Q_OBJECT

public:
    static constexpr int kMaxNameLength = 64;

    LayoutController(WorkspaceController *workspace, services::SettingsStore *settings,
                     QObject *parent = nullptr);

    // 从设置载入命名布局（忽略非对象项与不含面板标签的损坏项）。
    void load();

    // 规范化布局名称（去首尾空白）；空、超长或含控制字符返回空串。
    static QString normalizeName(const QString &raw);

    QStringList names() const;
    bool contains(const QString &name) const;
    // 未找到时返回默认构造的布局（hasPaneLayout() 为 false）。
    domain::LayoutConfig layoutFor(const QString &name) const;

    // 保存当前工作区为命名布局；同名须 replace=true 才覆盖。
    bool saveCurrent(const QString &name, bool replace = false, QString *error = nullptr);
    bool save(const QString &name, const domain::LayoutConfig &config, bool replace = false,
              QString *error = nullptr);
    // 把命名布局应用到工作区（面板/标签/比例/双栏/预览）。
    bool apply(const QString &name, QString *error = nullptr);
    bool remove(const QString &name, QString *error = nullptr);
    bool rename(const QString &oldName, const QString &newName, QString *error = nullptr);

signals:
    void layoutsChanged();

private:
    bool persist(const QJsonObject &next, QString *error);

    WorkspaceController *m_workspace = nullptr;
    services::SettingsStore *m_settings = nullptr;
    QJsonObject m_layouts;
};

} // namespace commands
} // namespace miaolan
