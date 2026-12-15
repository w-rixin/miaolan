#include "platform/linux/SingleInstance.h"

#include <QLocalServer>
#include <QLocalSocket>

#ifdef Q_OS_LINUX
#include <unistd.h>
#endif

namespace miaolan {
namespace platform {
namespace {

constexpr int kConnectTimeoutMs = 300;
constexpr int kProbeTimeoutMs = 200;
constexpr int kWriteTimeoutMs = 500;

QString sanitizeForSocketName(const QString &raw)
{
    QString out = raw;
    out.replace(QLatin1Char('/'), QLatin1Char('_'));
    out.replace(QLatin1Char('\\'), QLatin1Char('_'));
    out.replace(QLatin1Char(':'), QLatin1Char('_'));
    out.replace(QLatin1Char(' '), QLatin1Char('_'));
    return out;
}

QStringList splitLines(const QString &text)
{
    QStringList parts = text.split(QLatin1Char('\n'));
    parts.removeAll(QString());
    return parts;
}

} // namespace

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent), m_name(serverName())
{
}

SingleInstance::~SingleInstance()
{
    if (m_server) {
        m_server->close();
        QLocalServer::removeServer(m_name);
    }
}

QString SingleInstance::serverName()
{
    quint64 uid = 0;
#ifdef Q_OS_LINUX
    uid = static_cast<quint64>(::getuid());
#endif
    const QString display =
        sanitizeForSocketName(qEnvironmentVariable("DISPLAY", QStringLiteral("none")));
    return QStringLiteral("miaolan-%1-%2").arg(uid).arg(display);
}

bool SingleInstance::tryListen(QString *error)
{
    if (m_server) {
        return true;
    }

    // 先探测是否已有主实例在监听：能连上就说明它在运行，绝不抢占。
    {
        QLocalSocket probe;
        probe.connectToServer(m_name);
        if (probe.waitForConnected(kProbeTimeoutMs)) {
            probe.disconnectFromServer();
            if (error) {
                *error = QStringLiteral("已有实例在运行");
            }
            return false;
        }
    }

    // 连不上说明是上次异常退出残留的套接字文件，清理后再监听。
    QLocalServer::removeServer(m_name);
    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(m_name)) {
        if (error) {
            *error = m_server->errorString();
        }
        delete m_server;
        m_server = nullptr;
        return false;
    }
    connect(m_server, &QLocalServer::newConnection, this, &SingleInstance::onNewConnection);
    return true;
}

bool SingleInstance::notifyPrimary(const QStringList &args, QString *error)
{
    QLocalSocket socket;
    socket.connectToServer(m_name);
    if (!socket.waitForConnected(kConnectTimeoutMs)) {
        if (error) {
            *error = socket.errorString();
        }
        return false;
    }

    socket.write(args.join(QLatin1Char('\n')).toUtf8());
    socket.write("\n");
    socket.flush();
    const bool written = socket.waitForBytesWritten(kWriteTimeoutMs);
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState) {
        socket.waitForDisconnected(kWriteTimeoutMs);
    }
    if (!written && error) {
        *error = socket.errorString();
    }
    return written;
}

void SingleInstance::onNewConnection()
{
    while (m_server && m_server->hasPendingConnections()) {
        QLocalSocket *socket = m_server->nextPendingConnection();
        auto *buffer = new QByteArray();
        connect(socket, &QLocalSocket::readyRead, socket, [socket, buffer]() {
            buffer->append(socket->readAll());
        });
        connect(socket, &QLocalSocket::disconnected, socket, [this, socket, buffer]() {
            const QStringList args = splitLines(QString::fromUtf8(*buffer));
            delete buffer;
            socket->deleteLater();
            emit argumentsReceived(args);
        });
    }
}

} // namespace platform
} // namespace miaolan
