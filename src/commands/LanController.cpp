#include "commands/LanController.h"

#include "services/lan/LanDiscovery.h"
#include "services/lan/LanPathList.h"
#include "services/lan/LanTransferManager.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QHostInfo>
#include <QJsonObject>
#include <QUuid>

namespace miaolan {
namespace commands {

namespace {

const char kKey[] = "lan";

QString loadString(const QJsonObject &object, const QString &key, const QString &fallback)
{
    const QJsonValue value = object.value(key);
    return value.isString() && !value.toString().isEmpty() ? value.toString() : fallback;
}

} // namespace

LanController::LanController(services::SettingsStore *settings, QObject *parent)
    : QObject(parent),
      m_settings(settings)
{
    loadSettings();
}

LanController::~LanController()
{
    stop();
}

void LanController::loadSettings()
{
    const QJsonObject object = m_settings ? m_settings->value(QString::fromLatin1(kKey)).toObject()
                                          : QJsonObject();
    m_deviceId = loadString(object, QStringLiteral("deviceId"), QString());
    if (m_deviceId.isEmpty()) {
        m_deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    m_displayName = loadString(object, QStringLiteral("displayName"), QHostInfo::localHostName());
    m_userName = loadString(object, QStringLiteral("userName"), QString());
    m_inboxDir = loadString(object, QStringLiteral("inboxDir"), defaultInboxDir());
    m_autoAccept = object.contains(QStringLiteral("autoAccept"))
                       ? object.value(QStringLiteral("autoAccept")).toBool(true)
                       : true;
    m_notify = object.contains(QStringLiteral("notify"))
                   ? object.value(QStringLiteral("notify")).toBool(true)
                   : true;
    const int concurrent = object.value(QStringLiteral("maxConcurrent")).toInt(2);
    m_maxConcurrent = concurrent < 1 ? 1 : (concurrent > 8 ? 8 : concurrent);
    const int udp = object.value(QStringLiteral("udpPort")).toInt(28716);
    const int tcp = object.value(QStringLiteral("tcpPort")).toInt(28715);
    m_udpPort = static_cast<quint16>(udp > 0 && udp < 65536 ? udp : 28716);
    m_tcpPort = static_cast<quint16>(tcp > 0 && tcp < 65536 ? tcp : 28715);
}

void LanController::persist()
{
    if (!m_settings) {
        return;
    }
    QJsonObject object = m_settings->value(QString::fromLatin1(kKey)).toObject();
    object.insert(QStringLiteral("deviceId"), m_deviceId);
    object.insert(QStringLiteral("displayName"), m_displayName);
    object.insert(QStringLiteral("userName"), m_userName);
    object.insert(QStringLiteral("inboxDir"), m_inboxDir);
    object.insert(QStringLiteral("autoAccept"), m_autoAccept);
    object.insert(QStringLiteral("notify"), m_notify);
    object.insert(QStringLiteral("maxConcurrent"), m_maxConcurrent);
    object.insert(QStringLiteral("udpPort"), static_cast<int>(m_udpPort));
    object.insert(QStringLiteral("tcpPort"), static_cast<int>(m_tcpPort));
    m_settings->setValue(QString::fromLatin1(kKey), object);
    m_settings->save();
}

QString LanController::defaultInboxDir() const
{
    return QDir(QDir::homePath()).filePath(QStringLiteral("秒览接收"));
}

QString LanController::effectiveDisplayName() const
{
    const QString name = m_userName.trimmed();
    return name.isEmpty() ? m_displayName : name;
}

void LanController::applyIdentityToServices()
{
    const QString name = effectiveDisplayName();
    if (m_discovery) {
        m_discovery->setIdentity(m_displayName, m_userName.trimmed());
    }
    if (m_transfer) {
        m_transfer->setDisplayName(name);
    }
    emit displayNameChanged(name);
}

bool LanController::start(QString *error)
{
    if (m_discovery && m_discovery->isRunning()) {
        return true;
    }
    QDir().mkpath(m_inboxDir);

    m_discovery = new services::lan::LanDiscovery(m_deviceId, m_displayName, m_userName.trimmed(),
                                                  QHostInfo::localHostName(), m_tcpPort, this);
    m_transfer = new services::lan::LanTransferManager(m_deviceId, effectiveDisplayName(),
                                                       m_inboxDir, this);
    m_transfer->setMaxConcurrent(m_maxConcurrent);

    QString startError;
    if (!m_transfer->start(m_tcpPort, &startError)) {
        if (error) {
            *error = startError;
        }
        emit errorOccurred(startError);
        return false;
    }
    if (!m_discovery->start(m_udpPort, &startError)) {
        if (error) {
            *error = startError;
        }
        emit errorOccurred(startError);
        return false;
    }

    connect(m_discovery, &services::lan::LanDiscovery::peersChanged, this,
            &LanController::peersChanged);
    connect(m_transfer, &services::lan::LanTransferManager::transferChanged, this,
            &LanController::transferChanged);
    connect(m_transfer, &services::lan::LanTransferManager::fileReceived, this,
            &LanController::fileReceived);
    connect(m_transfer, &services::lan::LanTransferManager::errorOccurred, this,
            &LanController::errorOccurred);
    return true;
}

void LanController::stop()
{
    if (m_discovery) {
        m_discovery->stop();
        m_discovery->deleteLater();
        m_discovery = nullptr;
    }
    if (m_transfer) {
        m_transfer->stop();
        m_transfer->deleteLater();
        m_transfer = nullptr;
    }
}

bool LanController::isRunning() const
{
    return m_discovery && m_discovery->isRunning();
}

void LanController::setDisplayName(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed == m_displayName) {
        return;
    }
    m_displayName = trimmed;
    persist();
    applyIdentityToServices();
}

void LanController::setUserName(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed == m_userName) {
        return;
    }
    m_userName = trimmed;
    persist();
    applyIdentityToServices();
}

void LanController::setAutoAccept(bool enabled)
{
    if (m_autoAccept == enabled) {
        return;
    }
    m_autoAccept = enabled;
    persist();
}

void LanController::setNotify(bool enabled)
{
    if (m_notify == enabled) {
        return;
    }
    m_notify = enabled;
    persist();
}

void LanController::setInboxDir(const QString &dir)
{
    const QString trimmed = dir.trimmed();
    if (trimmed.isEmpty() || trimmed == m_inboxDir) {
        return;
    }
    m_inboxDir = trimmed;
    QDir().mkpath(m_inboxDir);
    if (m_transfer) {
        m_transfer->setInboxDir(m_inboxDir);
    }
    persist();
}

void LanController::setMaxConcurrent(int value)
{
    m_maxConcurrent = value < 1 ? 1 : (value > 8 ? 8 : value);
    persist();
    if (m_transfer) {
        m_transfer->setMaxConcurrent(m_maxConcurrent);
    }
}

QVector<domain::LanPeer> LanController::peers() const
{
    return m_discovery ? m_discovery->peers() : QVector<domain::LanPeer>();
}

QVector<domain::LanTransfer> LanController::tasks() const
{
    return m_transfer ? m_transfer->tasks() : QVector<domain::LanTransfer>();
}

QString LanController::inboxDir() const
{
    return m_inboxDir;
}

quint64 LanController::sendFile(const QString &peerId, const QString &filePath, QString *error)
{
    domain::LanPeer peer;
    if (!m_discovery || !m_discovery->findPeer(peerId, &peer) || !peer.online) {
        if (error) {
            *error = QStringLiteral("设备不在线或不存在");
        }
        return 0;
    }
    if (!m_transfer) {
        if (error) {
            *error = QStringLiteral("传输服务未启动");
        }
        return 0;
    }
    const QVector<services::lan::LanFileSpec> specs =
        services::lan::flattenLanPaths(QStringList() << filePath);
    if (specs.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未找到可发送的文件");
        }
        return 0;
    }
    return m_transfer->sendFile(peer.address, peer.tcpPort, specs.first().sourcePath,
                                domain::lanPeerDisplayName(peer), specs.first().relPath);
}

int LanController::sendFiles(const QString &peerId, const QStringList &filePaths, QString *error)
{
    domain::LanPeer peer;
    if (!m_discovery || !m_discovery->findPeer(peerId, &peer) || !peer.online) {
        if (error) {
            *error = QStringLiteral("设备不在线或不存在");
        }
        return 0;
    }
    if (!m_transfer) {
        if (error) {
            *error = QStringLiteral("传输服务未启动");
        }
        return 0;
    }
    const QVector<services::lan::LanFileSpec> specs = services::lan::flattenLanPaths(filePaths);
    if (specs.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未找到可发送的文件");
        }
        return 0;
    }
    int sent = 0;
    for (const services::lan::LanFileSpec &spec : specs) {
        if (m_transfer->sendFile(peer.address, peer.tcpPort, spec.sourcePath,
                                 domain::lanPeerDisplayName(peer), spec.relPath) > 0) {
            ++sent;
        }
    }
    return sent;
}

void LanController::cancelAll()
{
    if (m_transfer) {
        m_transfer->cancelAll();
    }
}

void LanController::setPorts(quint16 udp, quint16 tcp)
{
    const quint16 newUdp = udp > 1023 ? udp : static_cast<quint16>(28716);
    const quint16 newTcp = tcp > 1023 ? tcp : static_cast<quint16>(28715);
    if (newUdp == m_udpPort && newTcp == m_tcpPort) {
        return;
    }
    m_udpPort = newUdp;
    m_tcpPort = newTcp;
    persist();
}

bool LanController::retryTransfer(quint64 taskId, QString *error)
{
    if (!m_transfer || !m_transfer->retryTransfer(taskId)) {
        if (error) {
            *error = QStringLiteral("任务不存在或状态不允许重试");
        }
        return false;
    }
    return true;
}

} // namespace commands
} // namespace miaolan
