#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace miaolan {
namespace services {

// 用户配置：~/.config/miaolan/settings.json（原子写入，带 schemaVersion）。
class SettingsStore
{
public:
    SettingsStore();

    // 确保配置目录存在并载入 settings.json；目录不可用时返回 false。
    bool open(QString *error = nullptr);

    QString configDir() const;
    QString filePath() const;

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);

    bool save(QString *error = nullptr) const;

private:
    QJsonObject m_root;
    QString m_configDir;
    QString m_filePath;
};

} // namespace services
} // namespace miaolan
