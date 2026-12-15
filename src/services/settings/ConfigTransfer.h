#pragma once

#include <QJsonObject>
#include <QString>

namespace miaolan {
namespace services {

// 配置文件导出/导入：把 settings.json 顶层对象包成带格式标识与版本号的 JSON 包。
// makeBundle/parseBundle 为纯函数；文件读写用 QSaveFile 原子落盘。导出→导入往返内容一致。
class ConfigTransfer
{
public:
    static QString formatName(); // "miaolan-config"
    static int formatVersion();  // 当前包格式版本

    static QJsonObject makeBundle(const QJsonObject &settingsRoot, const QString &appVersion);
    // 校验并解出 settings 对象；失败时写入可读中文错误。
    static bool parseBundle(const QJsonObject &bundle, QJsonObject *settingsRoot,
                            QString *error = nullptr);

    static bool exportToFile(const QString &filePath, const QJsonObject &settingsRoot,
                             const QString &appVersion, QString *error = nullptr);
    static bool importFromFile(const QString &filePath, QJsonObject *settingsRoot,
                               QString *error = nullptr);
};

} // namespace services
} // namespace miaolan
