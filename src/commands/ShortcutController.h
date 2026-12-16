#pragma once

#include "commands/ShortcutPresets.h"

#include <QKeySequence>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

class CommandRegistry;

// 快捷键定制：默认快捷键随命令注册，用户覆盖持久化到 settings.json 的 "shortcuts" 键。
// 修改前校验冲突并写盘，写盘失败时回滚内存状态，避免界面与配置不一致。
// 方案：settings 的 "shortcutScheme" 记录当前方案 ID（空串表示自定义），
//       "shortcutSchemes" 保存用户另存的方案列表。
class ShortcutController : public QObject
{
    Q_OBJECT

public:
    ShortcutController(CommandRegistry *registry, services::SettingsStore *settings,
                       QObject *parent = nullptr);

    // 从设置载入覆盖并应用到命令注册表（未配置视为无覆盖）。
    void load();

    CommandRegistry *registry() const { return m_registry; }

    // 设置快捷键（空序列表示显式取消该命令的快捷键）；冲突或写盘失败返回 false。
    bool setShortcut(const QString &id, const QKeySequence &sequence, QString *error = nullptr);
    // 恢复某命令的默认快捷键。
    bool resetShortcut(const QString &id, QString *error = nullptr);
    // 恢复全部命令的默认快捷键。
    bool resetAll(QString *error = nullptr);

    // 快捷键方案：内置方案 + 用户另存的方案。
    QVector<ShortcutPreset> presets() const;
    // 当前方案 ID；自定义或未配置时为空串。
    QString activePresetId() const;
    // 应用方案：清空现有覆盖后按方案生效并持久化；冲突或写盘失败时回滚。
    bool applyPreset(const QString &id, QString *error = nullptr);
    // 把当前覆盖另存为命名方案；presetId 返回新方案 ID（"user:<序号>"）。
    bool savePreset(const QString &name, QString *presetId = nullptr,
                    QString *error = nullptr);
    // 删除用户方案（内置方案不可删除）；删除当前方案时回到自定义状态。
    bool removePreset(const QString &id, QString *error = nullptr);

    // 导出/导入当前快捷键覆盖（JSON 文件，含格式标识与版本号）。
    bool exportShortcuts(const QString &filePath, QString *error = nullptr) const;
    bool importShortcuts(const QString &filePath, QString *error = nullptr);

private:
    bool persist(QString *error);
    void syncSettingsRoot();
    // 校验并原子应用覆盖表（先清空再应用）；失败回滚。
    bool applyOverrides(const QJsonObject &overrides, const QString &schemeId, QString *error);

    CommandRegistry *m_registry = nullptr;
    services::SettingsStore *m_settings = nullptr;
};

} // namespace commands
} // namespace miaolan
