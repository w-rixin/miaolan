#include "platform/linux/DefaultFileManager.h"

#include "domain/MimeApps.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace miaolan {
namespace platform {
namespace {

bool readTextFile(const QString &path, QString *content, QString *error)
{
    content->clear();
    QFile file(path);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("无法读取 %1：%2").arg(path, file.errorString());
        }
        return false;
    }
    *content = QString::fromUtf8(file.readAll());
    return true;
}

bool writeTextFileAtomic(const QString &path, const QString &content, QString *error)
{
    const QString dir = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(dir)) {
        if (error) {
            *error = QStringLiteral("无法创建目录：%1").arg(dir);
        }
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QStringLiteral("无法写入 %1：%2").arg(path, file.errorString());
        }
        return false;
    }
    file.write(content.toUtf8());
    if (!file.commit()) {
        if (error) {
            *error = QStringLiteral("保存 %1 失败：%2").arg(path, file.errorString());
        }
        return false;
    }
    return true;
}

} // namespace

QString DefaultFileManager::desktopId()
{
    return QStringLiteral("miaolan.desktop");
}

QString DefaultFileManager::filePath()
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    if (configDir.isEmpty()) {
        configDir = QDir::homePath() + QStringLiteral("/.config");
    }
    return configDir + QStringLiteral("/mimeapps.list");
}

bool DefaultFileManager::isDefault(QString *error)
{
    return isDefaultInFile(filePath(), error);
}

bool DefaultFileManager::setAsDefault(QString *error)
{
    return setDefaultInFile(filePath(), true, error);
}

bool DefaultFileManager::restoreDefault(QString *error)
{
    return setDefaultInFile(filePath(), false, error);
}

bool DefaultFileManager::isDefaultInFile(const QString &path, QString *error)
{
    QString content;
    if (!readTextFile(path, &content, error)) {
        return false;
    }
    return domain::isDirectoryDefault(content, desktopId());
}

bool DefaultFileManager::setDefaultInFile(const QString &path, bool enable, QString *error)
{
    QString content;
    if (!readTextFile(path, &content, error)) {
        return false;
    }
    bool changed = false;
    const QString updated = enable
                                ? domain::setDirectoryDefault(content, desktopId(), &changed)
                                : domain::clearDirectoryDefault(content, &changed);
    if (!changed) {
        return true;
    }
    return writeTextFileAtomic(path, updated, error);
}

} // namespace platform
} // namespace miaolan
