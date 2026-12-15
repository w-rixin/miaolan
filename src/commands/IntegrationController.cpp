#include "commands/IntegrationController.h"

#include "platform/linux/DefaultFileManager.h"
#include "services/settings/ConfigTransfer.h"
#include "services/settings/SettingsStore.h"

#include <QCoreApplication>
#include <QJsonObject>

namespace miaolan {
namespace commands {

IntegrationController::IntegrationController(services::SettingsStore *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
}

bool IntegrationController::isDefaultFileManager() const
{
    return platform::DefaultFileManager::isDefault();
}

bool IntegrationController::setDefaultFileManager(bool enable, QString *error)
{
    const bool ok = enable ? platform::DefaultFileManager::setAsDefault(error)
                           : platform::DefaultFileManager::restoreDefault(error);
    if (ok) {
        emit defaultFileManagerChanged(platform::DefaultFileManager::isDefault());
    }
    return ok;
}

bool IntegrationController::exportConfig(const QString &filePath, QString *error) const
{
    if (!m_settings) {
        if (error) {
            *error = QStringLiteral("配置存储不可用");
        }
        return false;
    }
    return services::ConfigTransfer::exportToFile(filePath, m_settings->rootObject(),
                                                  QCoreApplication::applicationVersion(), error);
}

bool IntegrationController::importConfig(const QString &filePath, QString *error)
{
    if (!m_settings) {
        if (error) {
            *error = QStringLiteral("配置存储不可用");
        }
        return false;
    }
    QJsonObject settingsRoot;
    if (!services::ConfigTransfer::importFromFile(filePath, &settingsRoot, error)) {
        return false;
    }
    m_settings->replaceFrom(settingsRoot);
    if (!m_settings->save(error)) {
        return false;
    }
    emit configImported();
    return true;
}

} // namespace commands
} // namespace miaolan
