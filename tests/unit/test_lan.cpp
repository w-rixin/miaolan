#include "domain/LanModels.h"
#include "services/lan/LanProtocol.h"

#include <QJsonObject>
#include <QStringList>
#include <QtEndian>
#include <QtTest>

#include <cstring>

class TestLan : public QObject
{
    Q_OBJECT

private slots:
    void crc32KnownValues();
    void frameRoundTrip();
    void framePartialBuffer();
    void frameBadMagic();
    void frameOversize();
    void peerJsonRoundTrip();
    void titlesNotEmpty();
};

void TestLan::crc32KnownValues()
{
    using miaolan::services::lan::crc32;
    QCOMPARE(crc32(QByteArray()), 0u);
    QCOMPARE(crc32(QByteArray("123456789", 9)), 0xCBF43926u);
}

void TestLan::frameRoundTrip()
{
    using namespace miaolan::services::lan;
    QJsonObject header = offerHeader(QStringLiteral("报告.pdf"), 12345, QStringLiteral("报告.pdf"),
                                     QStringLiteral("张三"));
    const QByteArray payload = QByteArrayLiteral("hello world");
    const QByteArray bytes = buildFrame(header, payload);
    QVERIFY(!bytes.isEmpty());

    const LanFrame frame = readFrame(bytes);
    QCOMPARE(frame.frameSize, bytes.size());
    QCOMPARE(frame.type, FrameType::Offer);
    QCOMPARE(frame.payload, payload);
    QCOMPARE(frame.header.value(QStringLiteral("n")).toString(), QStringLiteral("报告.pdf"));
    QCOMPARE(frame.header.value(QStringLiteral("fn")).toString(), QStringLiteral("张三"));
    QCOMPARE(frame.header.value(QStringLiteral("s")).toVariant().toLongLong(),
             static_cast<qint64>(12345));
}

void TestLan::framePartialBuffer()
{
    using namespace miaolan::services::lan;
    const QByteArray bytes = buildFrame(dataHeader(3, crc32(QByteArrayLiteral("abc"))),
                                        QByteArrayLiteral("abc"));
    QVERIFY(!bytes.isEmpty());
    for (int cut = 1; cut < bytes.size(); ++cut) {
        const LanFrame frame = readFrame(bytes.left(cut));
        QVERIFY2(frame.frameSize < 0, "截断帧不应被解析为完整帧");
    }
    const LanFrame full = readFrame(bytes);
    QCOMPARE(full.frameSize, bytes.size());
    QCOMPARE(full.type, FrameType::Data);
    QCOMPARE(full.header.value(QStringLiteral("seq")).toInt(), 3);
}

void TestLan::frameBadMagic()
{
    using namespace miaolan::services::lan;
    QByteArray bytes = buildFrame(simpleHeader(FrameType::Done), QByteArray());
    QVERIFY(bytes.size() > 4);
    bytes[0] = 'X';
    const LanFrame frame = readFrame(bytes);
    QCOMPARE(frame.frameSize, -2);
}

void TestLan::frameOversize()
{
    using namespace miaolan::services::lan;
    QByteArray bytes = buildFrame(simpleHeader(FrameType::Done), QByteArray());
    QVERIFY(bytes.size() >= miaolan::services::lan::frame::kFixedSize);
    // 篡改 payloadLen 为超大值（大端）。
    const quint32 huge = qToBigEndian(static_cast<quint32>(miaolan::services::lan::frame::kMaxPayload + 1));
    std::memcpy(bytes.data() + miaolan::services::lan::frame::kMagicSize +
                    miaolan::services::lan::frame::kLengthSize,
                &huge, 4);
    const LanFrame frame = readFrame(bytes);
    QCOMPARE(frame.frameSize, -2);
}

void TestLan::peerJsonRoundTrip()
{
    using namespace miaolan::domain;
    LanPeer peer;
    peer.deviceId = QStringLiteral("uuid-123");
    peer.name = QStringLiteral("张三的电脑");
    peer.host = QStringLiteral("kylin-pc");
    peer.tcpPort = 28715;
    const QString json = lanPeerToJson(peer);
    LanPeer parsed;
    QVERIFY(lanPeerFromJson(json, &parsed));
    QCOMPARE(parsed.deviceId, peer.deviceId);
    QCOMPARE(parsed.name, peer.name);
    QCOMPARE(parsed.host, peer.host);
    QCOMPARE(parsed.tcpPort, peer.tcpPort);
    QVERIFY(!lanPeerFromJson(QStringLiteral("{not json"), &parsed));
}

void TestLan::titlesNotEmpty()
{
    using namespace miaolan::domain;
    QVERIFY(!lanDirectionTitle(LanDirection::Outgoing).isEmpty());
    QVERIFY(!lanDirectionTitle(LanDirection::Incoming).isEmpty());
    QVERIFY(!lanTransferStateTitle(LanTransferState::Transferring).isEmpty());
    QVERIFY(!lanTransferStateTitle(LanTransferState::Done).isEmpty());
}

QTEST_GUILESS_MAIN(TestLan)
#include "test_lan.moc"
