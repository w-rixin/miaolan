#pragma once

#include <QObject>
#include <QString>

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

// 系统集成门面：默认文件管理器注册 + 配置导出/导入。
// ui 只通过本类调用（ui 不得直接触碰 platform/services 文件 IO）。
class IntegrationController : public QObject
{
    Q_OBJECT

public:
    explicit IntegrationController(services::SettingsStore *settings, QObject *parent = nullptr);

    // 当前是否已注册为目录的默认打开程序（读取 mimeapps.list，不修改系统）。
    bool isDefaultFileManager() const;
    // 注册/撤下默认文件管理器；失败时给出中文错误并返回 false。
    bool setDefaultFileManager(bool enable, QString *error = nullptr);

    // 把当前设置（含外观、布局、检索根目录等）导出为 JSON 配置包。
    bool exportConfig(const QString &filePath, QString *error = nullptr) const;
    // 导入配置包并覆盖 settings.json（外观立即生效，其余项重启秒览后生效）。
    bool importConfig(const QString &filePath, QString *error = nullptr);

signals:
    void defaultFileManagerChanged(bool isDefault);
    void configExported(const QString &filePath);
    void configImported();

private:
    services::SettingsStore *m_settings = nullptr;
};

} // namespace commands
} // namespace miaolan
