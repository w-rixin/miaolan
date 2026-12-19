#include "platform/linux/DefaultFileManager.h"

#include "domain/MimeApps.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>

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

// 让 GIO/Peony 立即重新读取目录关联。命令不存在时忽略，文件写入本身已是持久生效。
void refreshSystemAssociation()
{
    QStringList gioArgs;
    gioArgs << QStringLiteral("mime") << QStringLiteral("inode/directory")
            << DefaultFileManager::desktopId();
    QProcess::execute(QStringLiteral("gio"), gioArgs);

    QStringList xdgArgs;
    xdgArgs << QStringLiteral("default") << DefaultFileManager::desktopId()
            << QStringLiteral("inode/directory");
    QProcess::execute(QStringLiteral("xdg-mime"), xdgArgs);

    const QString applications = QDir::homePath()
                                 + QStringLiteral("/.local/share/applications");
    if (QFileInfo::exists(applications)) {
        QStringList updateArgs;
        updateArgs << QStringLiteral("-q") << applications;
        QProcess::execute(QStringLiteral("update-desktop-database"), updateArgs);
    }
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

QString DefaultFileManager::legacyFilePath()
{
    return QDir::homePath()
           + QStringLiteral("/.local/share/applications/mimeapps.list");
}

bool DefaultFileManager::isDefault(QString *error)
{
    if (isDefaultInFile(filePath(), error) || isDefaultInFile(legacyFilePath(), error)) {
        return true;
    }
    // 文件未写入但 GIO 已改过默认时也应显示已设置。
    QProcess process;
    process.start(QStringLiteral("gio"),
                  {QStringLiteral("mime"), QStringLiteral("inode/directory")});
    if (process.waitForFinished(2000)) {
        const QString output = QString::fromUtf8(process.readAllStandardOutput());
        if (output.contains(desktopId())) {
            return true;
        }
    }
    return false;
}

bool DefaultFileManager::setAsDefault(QString *error)
{
    bool ok = true;
    if (!setDefaultInFile(filePath(), true, error)) {
        ok = false;
    }
    if (!setDefaultInFile(legacyFilePath(), true, error)) {
        ok = false;
    }
    refreshSystemAssociation();
    return ok;
}

bool DefaultFileManager::restoreDefault(QString *error)
{
    bool ok = true;
    if (!setDefaultInFile(filePath(), false, error)) {
        ok = false;
    }
    if (!setDefaultInFile(legacyFilePath(), false, error)) {
        ok = false;
    }
    return ok;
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
