#include "domain/LanModels.h"

#include <QJsonDocument>

namespace miaolan {
namespace domain {

QString lanDirectionTitle(LanDirection direction)
{
    switch (direction) {
    case LanDirection::Outgoing:
        return QStringLiteral("发送");
    case LanDirection::Incoming:
        return QStringLiteral("接收");
    }
    return QString();
}

QString lanTransferStateTitle(LanTransferState state)
{
    switch (state) {
    case LanTransferState::Queued:
        return QStringLiteral("等待中");
    case LanTransferState::Transferring:
        return QStringLiteral("传输中");
    case LanTransferState::Done:
        return QStringLiteral("已完成");
    case LanTransferState::Failed:
        return QStringLiteral("失败");
    case LanTransferState::Cancelled:
        return QStringLiteral("已取消");
    }
    return QString();
}

QString lanPeerToJson(const LanPeer &peer)
{
    QJsonObject object;
    object.insert(QStringLiteral("v"), 1);
    object.insert(QStringLiteral("id"), peer.deviceId);
    object.insert(QStringLiteral("name"), peer.name);
    if (!peer.userName.trimmed().isEmpty()) {
        object.insert(QStringLiteral("user"), peer.userName.trimmed());
    }
    object.insert(QStringLiteral("host"), peer.host);
    object.insert(QStringLiteral("tcp"), static_cast<int>(peer.tcpPort));
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

bool lanPeerFromJson(const QString &text, LanPeer *peer)
{
    if (!peer) {
        return false;
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return false;
    }
    const QJsonObject object = document.object();
    if (object.value(QStringLiteral("v")).toInt() != 1) {
        return false;
    }
    peer->deviceId = object.value(QStringLiteral("id")).toString();
    peer->name = object.value(QStringLiteral("name")).toString();
    peer->userName = object.value(QStringLiteral("user")).toString().trimmed();
    peer->host = object.value(QStringLiteral("host")).toString();
    peer->tcpPort = static_cast<quint16>(object.value(QStringLiteral("tcp")).toInt());
    return !peer->deviceId.isEmpty() && peer->tcpPort > 0;
}

QString lanPeerDisplayName(const LanPeer &peer)
{
    return peer.userName.trimmed().isEmpty() ? peer.name : peer.userName.trimmed();
}

} // namespace domain
} // namespace miaolan
