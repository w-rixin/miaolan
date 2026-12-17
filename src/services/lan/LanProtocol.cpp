#include "services/lan/LanProtocol.h"

#include <QJsonDocument>
#include <QJsonParseError>

#include <QtEndian>

#include <cstring>

namespace miaolan {
namespace services {
namespace lan {
namespace {

const char kMagic[frame::kMagicSize] = {'M', 'L', 'N', '1'};

int headerType(const QJsonObject &header)
{
    return header.value(QStringLiteral("t")).toInt(static_cast<int>(FrameType::Cancel));
}

} // namespace

quint64 nextLanTaskId()
{
    static quint64 counter = 0;
    return ++counter;
}

quint32 crc32(const QByteArray &data)
{
    static quint32 table[256] = {};
    static bool initialized = false;
    if (!initialized) {
        for (quint32 i = 0; i < 256; ++i) {
            quint32 value = i;
            for (int bit = 0; bit < 8; ++bit) {
                value = (value & 1u) ? (0xEDB88320u ^ (value >> 1)) : (value >> 1);
            }
            table[i] = value;
        }
        initialized = true;
    }
    quint32 crc = 0xFFFFFFFFu;
    const char *bytes = data.constData();
    for (int i = 0; i < data.size(); ++i) {
        crc = table[(crc ^ static_cast<quint8>(bytes[i])) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

QByteArray buildFrame(const QJsonObject &header, const QByteArray &payload)
{
    QJsonObject body = header;
    if (!body.contains(QStringLiteral("t"))) {
        body.insert(QStringLiteral("t"), static_cast<int>(FrameType::Cancel));
    }
    const QByteArray headerBytes = QJsonDocument(body).toJson(QJsonDocument::Compact);
    if (headerBytes.isEmpty() || headerBytes.size() > frame::kMaxHeader ||
        payload.size() > frame::kMaxPayload) {
        return QByteArray();
    }

    QByteArray out;
    out.reserve(frame::kFixedSize + headerBytes.size() + payload.size());
    out.append(kMagic, frame::kMagicSize);
    const quint32 headerLen = qToBigEndian(static_cast<quint32>(headerBytes.size()));
    const quint32 payloadLen = qToBigEndian(static_cast<quint32>(payload.size()));
    out.append(reinterpret_cast<const char *>(&headerLen), frame::kLengthSize);
    out.append(reinterpret_cast<const char *>(&payloadLen), frame::kLengthSize);
    out.append(headerBytes);
    out.append(payload);
    return out;
}

LanFrame readFrame(const QByteArray &buffer)
{
    LanFrame result;
    if (buffer.size() < frame::kFixedSize) {
        return result;
    }
    if (std::memcmp(buffer.constData(), kMagic, frame::kMagicSize) != 0) {
        result.frameSize = -2;
        return result;
    }
    const quint32 headerLenBE = qFromBigEndian<quint32>(
        reinterpret_cast<const uchar *>(buffer.constData() + frame::kMagicSize));
    const quint32 payloadLenBE = qFromBigEndian<quint32>(
        reinterpret_cast<const uchar *>(buffer.constData() + frame::kMagicSize +
                                        frame::kLengthSize));
    if (headerLenBE == 0 || headerLenBE > frame::kMaxHeader ||
        payloadLenBE > frame::kMaxPayload) {
        result.frameSize = -2;
        return result;
    }
    const int total = frame::kFixedSize + static_cast<int>(headerLenBE + payloadLenBE);
    if (buffer.size() < total) {
        return result;
    }

    QJsonParseError parseError;
    const QByteArray headerBytes = buffer.mid(frame::kFixedSize, static_cast<int>(headerLenBE));
    const QJsonDocument document = QJsonDocument::fromJson(headerBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        result.frameSize = -2;
        return result;
    }
    result.header = document.object();
    result.type = static_cast<FrameType>(headerType(result.header));
    result.payload = buffer.mid(frame::kFixedSize + static_cast<int>(headerLenBE),
                                static_cast<int>(payloadLenBE));
    result.frameSize = total;
    return result;
}

QJsonObject offerHeader(const QString &name, qint64 size, const QString &relPath,
                        const QString &fromName)
{
    QJsonObject header;
    header.insert(QStringLiteral("t"), static_cast<int>(FrameType::Offer));
    header.insert(QStringLiteral("n"), name);
    header.insert(QStringLiteral("s"), size);
    header.insert(QStringLiteral("p"), relPath);
    header.insert(QStringLiteral("fn"), fromName);
    return header;
}

QJsonObject dataHeader(int seq, quint32 crc)
{
    QJsonObject header;
    header.insert(QStringLiteral("t"), static_cast<int>(FrameType::Data));
    header.insert(QStringLiteral("seq"), seq);
    header.insert(QStringLiteral("crc"), static_cast<qint64>(crc));
    return header;
}

QJsonObject ackHeader(int seq)
{
    QJsonObject header;
    header.insert(QStringLiteral("t"), static_cast<int>(FrameType::Ack));
    header.insert(QStringLiteral("seq"), seq);
    return header;
}

QJsonObject ackHeader(bool ok, const QString &reason)
{
    QJsonObject header;
    header.insert(QStringLiteral("t"), static_cast<int>(FrameType::Ack));
    header.insert(QStringLiteral("ok"), ok);
    header.insert(QStringLiteral("why"), reason);
    return header;
}

QJsonObject simpleHeader(FrameType type)
{
    QJsonObject header;
    header.insert(QStringLiteral("t"), static_cast<int>(type));
    return header;
}

QJsonObject ackResumeHeader(qint64 offset)
{
    QJsonObject header;
    header.insert(QStringLiteral("t"), static_cast<int>(FrameType::Ack));
    header.insert(QStringLiteral("seq"), -1);
    header.insert(QStringLiteral("off"), offset);
    return header;
}

} // namespace lan
} // namespace services
} // namespace miaolan
