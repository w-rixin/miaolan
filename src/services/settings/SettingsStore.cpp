#include "services/settings/SettingsStore.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSaveFile>
#include <QStandardPaths>

namespace miaolan {
namespace services {
namespace {

constexpr int kSchemaVersion = 1;
constexpr char kSchemaVersionKey[] = "schemaVersion";
constexpr char kWindowGeometryKey[] = "windowGeometry";

QString key(const char *name)
{
    return QString::fromLatin1(name);
}

} // namespace

SettingsStore::SettingsStore()
    : m_configDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)),
      m_filePath(m_configDir + QStringLiteral("/settings.json"))
{
}

QString SettingsStore::configDir() const
{
    return m_configDir;
}

QString SettingsStore::filePath() const
{
    return m_filePath;
}

bool SettingsStore::open(QString *error)
{
    if (!QDir().mkpath(m_configDir)) {
        if (error) {
            *error = QStringLiteral("无法创建配置目录：%1").arg(m_configDir);
        }
        return false;
    }

    m_root = QJsonObject();
    m_root.insert(key(kSchemaVersionKey), kSchemaVersion);

    QFile file(m_filePath);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("无法读取配置：%1").arg(file.errorString());
        }
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning().noquote() << QStringLiteral("配置文件损坏，已忽略：%1").arg(m_filePath);
        return true; // 保留默认空配置，下次保存时重建
    }

    m_root = doc.object();
    m_root.insert(key(kSchemaVersionKey), kSchemaVersion);
    return true;
}

QByteArray SettingsStore::windowGeometry() const
{
    return QByteArray::fromBase64(m_root.value(key(kWindowGeometryKey)).toString().toLatin1());
}

void SettingsStore::setWindowGeometry(const QByteArray &geometry)
{
    m_root.insert(key(kWindowGeometryKey), QString::fromLatin1(geometry.toBase64()));
}

bool SettingsStore::save(QString *error) const
{
    if (!QDir().mkpath(m_configDir)) {
        if (error) {
            *error = QStringLiteral("无法创建配置目录：%1").arg(m_configDir);
        }
        return false;
    }

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QStringLiteral("无法写入配置：%1").arg(file.errorString());
        }
        return false;
    }
    file.write(QJsonDocument(m_root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error) {
            *error = QStringLiteral("保存配置失败：%1").arg(file.errorString());
        }
        return false;
    }
    return true;
}

} // namespace services
} // namespace miaolan
