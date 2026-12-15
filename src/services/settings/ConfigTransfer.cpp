#include "services/settings/ConfigTransfer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSaveFile>

namespace miaolan {
namespace services {

QString ConfigTransfer::formatName()
{
    return QStringLiteral("miaolan-config");
}

int ConfigTransfer::formatVersion()
{
    return 1;
}

QJsonObject ConfigTransfer::makeBundle(const QJsonObject &settingsRoot, const QString &appVersion)
{
    QJsonObject bundle;
    bundle.insert(QStringLiteral("format"), formatName());
    bundle.insert(QStringLiteral("formatVersion"), formatVersion());
    bundle.insert(QStringLiteral("appVersion"), appVersion);
    bundle.insert(QStringLiteral("settings"), settingsRoot);
    return bundle;
}

bool ConfigTransfer::parseBundle(const QJsonObject &bundle, QJsonObject *settingsRoot,
                                 QString *error)
{
    if (bundle.value(QStringLiteral("format")).toString() != formatName()) {
        if (error) {
            *error = QStringLiteral("不是秒览配置文件（缺少 format 标识）");
        }
        return false;
    }
    const QJsonValue versionValue = bundle.value(QStringLiteral("formatVersion"));
    const int version = versionValue.isDouble() ? versionValue.toInt() : 0;
    if (version <= 0) {
        if (error) {
            *error = QStringLiteral("配置文件缺少有效的 formatVersion");
        }
        return false;
    }
    if (version > formatVersion()) {
        if (error) {
            *error = QStringLiteral("配置文件版本（%1）高于当前程序支持的版本（%2），请升级秒览")
                         .arg(version)
                         .arg(formatVersion());
        }
        return false;
    }
    const QJsonValue settings = bundle.value(QStringLiteral("settings"));
    if (!settings.isObject()) {
        if (error) {
            *error = QStringLiteral("配置文件缺少 settings 对象");
        }
        return false;
    }
    if (settingsRoot) {
        *settingsRoot = settings.toObject();
    }
    return true;
}

bool ConfigTransfer::exportToFile(const QString &filePath, const QJsonObject &settingsRoot,
                                  const QString &appVersion, QString *error)
{
    if (filePath.trimmed().isEmpty()) {
        if (error) {
            *error = QStringLiteral("未指定导出文件路径");
        }
        return false;
    }
    const QString dir = QFileInfo(filePath).absolutePath();
    if (!QDir().mkpath(dir)) {
        if (error) {
            *error = QStringLiteral("无法创建目录：%1").arg(dir);
        }
        return false;
    }
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QStringLiteral("无法写入 %1：%2").arg(filePath, file.errorString());
        }
        return false;
    }
    const QJsonObject bundle = makeBundle(settingsRoot, appVersion);
    file.write(QJsonDocument(bundle).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error) {
            *error = QStringLiteral("保存 %1 失败：%2").arg(filePath, file.errorString());
        }
        return false;
    }
    return true;
}

bool ConfigTransfer::importFromFile(const QString &filePath, QJsonObject *settingsRoot,
                                    QString *error)
{
    QFile file(filePath);
    if (!file.exists()) {
        if (error) {
            *error = QStringLiteral("文件不存在：%1").arg(filePath);
        }
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("无法读取 %1：%2").arg(filePath, file.errorString());
        }
        return false;
    }
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) {
            *error = QStringLiteral("配置文件不是有效的 JSON：%1").arg(parseError.errorString());
        }
        return false;
    }
    if (!doc.isObject()) {
        if (error) {
            *error = QStringLiteral("配置文件顶层必须是 JSON 对象");
        }
        return false;
    }
    return parseBundle(doc.object(), settingsRoot, error);
}

} // namespace services
} // namespace miaolan
