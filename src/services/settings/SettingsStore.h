#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QString>

namespace miaolan {
namespace services {

// 用户配置：~/.config/miaolan/settings.json（原子写入，带 schemaVersion）。
class SettingsStore
{
public:
    // configDir 为空时使用系统默认配置目录（~/.config/miaolan）；测试可传入临时目录。
    explicit SettingsStore(const QString &configDir = QString());

    // 确保配置目录存在并载入 settings.json；目录不可用时返回 false。
    bool open(QString *error = nullptr);

    QString configDir() const;
    QString filePath() const;

    // 按顶层键读写 JSON 值（如 "layout"）。
    QJsonValue value(const QString &key) const;
    void setValue(const QString &key, const QJsonValue &value);

    bool save(QString *error = nullptr) const;

private:
    QJsonObject m_root;
    QString m_configDir;
    QString m_filePath;
};

} // namespace services
} // namespace miaolan
