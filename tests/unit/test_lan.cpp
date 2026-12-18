#include "commands/LanController.h"
#include "domain/LanModels.h"
#include "infra/PathUtils.h"
#include "services/lan/LanPathList.h"
#include "services/lan/LanProtocol.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QStringList>
#include <QTemporaryDir>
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
    void displayNamePrefersUserName();
    void userNamePersisted();
    void titlesNotEmpty();
    void pathSanitize();
    void resumeKeyAndAck();
    void flattenFiles();
    void inboxCandidates();
    void taskIdMonotonic();
    void parentPath();
    void transferDefaults();
    void unsafeRelPathRejected();
    void inboxEscapeRejected();
    void symlinkNotFollowed();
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
    peer.userName = QStringLiteral("张三");
    peer.host = QStringLiteral("kylin-pc");
    peer.tcpPort = 28715;
    const QString json = lanPeerToJson(peer);
    LanPeer parsed;
    QVERIFY(lanPeerFromJson(json, &parsed));
    QCOMPARE(parsed.deviceId, peer.deviceId);
    QCOMPARE(parsed.name, peer.name);
    QCOMPARE(parsed.userName, peer.userName);
    QCOMPARE(parsed.host, peer.host);
    QCOMPARE(parsed.tcpPort, peer.tcpPort);
    QVERIFY(!lanPeerFromJson(QStringLiteral("{not json"), &parsed));
}

void TestLan::displayNamePrefersUserName()
{
    using namespace miaolan::domain;
    LanPeer peer;
    peer.name = QStringLiteral("kylin-pc");
    QCOMPARE(lanPeerDisplayName(peer), QStringLiteral("kylin-pc"));
    peer.userName = QStringLiteral("张三");
    QCOMPARE(lanPeerDisplayName(peer), QStringLiteral("张三"));
    peer.userName = QStringLiteral("  ");
    QCOMPARE(lanPeerDisplayName(peer), QStringLiteral("kylin-pc"));
}

void TestLan::userNamePersisted()
{
    using namespace miaolan;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    services::SettingsStore store(dir.path());
    QVERIFY(store.open());
    {
        commands::LanController controller(&store);
        controller.setUserName(QStringLiteral("  张三  "));
        QCOMPARE(controller.userName(), QStringLiteral("张三"));
    }
    services::SettingsStore reloaded(dir.path());
    QVERIFY(reloaded.open());
    commands::LanController controller(&reloaded);
    QCOMPARE(controller.userName(), QStringLiteral("张三"));
}

void TestLan::titlesNotEmpty()
{
    using namespace miaolan::domain;
    QVERIFY(!lanDirectionTitle(LanDirection::Outgoing).isEmpty());
    QVERIFY(!lanDirectionTitle(LanDirection::Incoming).isEmpty());
    QVERIFY(!lanTransferStateTitle(LanTransferState::Transferring).isEmpty());
    QVERIFY(!lanTransferStateTitle(LanTransferState::Done).isEmpty());
}

void TestLan::pathSanitize()
{
    using namespace miaolan::services::lan;
    QCOMPARE(safeLanRelPath(QStringLiteral("a/../b/./c.txt")), QStringLiteral("a/b/c.txt"));
    QCOMPARE(safeLanRelPath(QStringLiteral("C:\\Users\\me\\x.docx")),
             QStringLiteral("Users/me/x.docx"));
    QCOMPARE(safeLanRelPath(QStringLiteral("///")), QStringLiteral("未命名文件"));
}

void TestLan::resumeKeyAndAck()
{
    using namespace miaolan::services::lan;
    QVERIFY(lanResumeKey(QStringLiteral("a.txt"), 10) != lanResumeKey(QStringLiteral("a.txt"), 11));

    const QJsonObject ack = ackResumeHeader(65536);
    QCOMPARE(ack.value(QStringLiteral("t")).toInt(), static_cast<int>(FrameType::Ack));
    QCOMPARE(ack.value(QStringLiteral("seq")).toInt(), -1);
    QCOMPARE(ack.value(QStringLiteral("off")).toVariant().toLongLong(), static_cast<qint64>(65536));

    const QByteArray bytes = buildFrame(ack, QByteArray());
    const LanFrame frame = readFrame(bytes);
    QCOMPARE(frame.type, FrameType::Ack);
    QCOMPARE(frame.header.value(QStringLiteral("off")).toVariant().toLongLong(),
             static_cast<qint64>(65536));
}

void TestLan::flattenFiles()
{
    using namespace miaolan::services::lan;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString root = dir.path();
    QVERIFY(QDir(root).mkpath(QStringLiteral("folder/sub")));
    QFile first(root + QStringLiteral("/folder/a.txt"));
    QVERIFY(first.open(QIODevice::WriteOnly));
    first.write("hello");
    first.close();
    QFile second(root + QStringLiteral("/folder/sub/b.txt"));
    QVERIFY(second.open(QIODevice::WriteOnly));
    second.write("world!");
    second.close();

    const QVector<LanFileSpec> expanded = flattenLanPaths(QStringList() << (root + QStringLiteral("/folder")));
    QCOMPARE(expanded.size(), 2);
    bool sawA = false;
    bool sawB = false;
    for (const LanFileSpec &spec : expanded) {
        QVERIFY(spec.size > 0);
        if (spec.relPath.endsWith(QStringLiteral("a.txt"))) {
            sawA = true;
        } else if (spec.relPath.endsWith(QStringLiteral("sub/b.txt"))) {
            sawB = true;
        }
        QVERIFY(spec.relPath.startsWith(QStringLiteral("folder/")));
    }
    QVERIFY(sawA);
    QVERIFY(sawB);

    const QVector<LanFileSpec> missing = flattenLanPaths(QStringList() << (root + QStringLiteral("/none")));
    QVERIFY(missing.isEmpty());
}

void TestLan::inboxCandidates()
{
    using namespace miaolan::services::lan;
    const QDir inbox(QStringLiteral("/tmp/inbox"));
    const QStringList candidates = lanInboxCandidates(inbox.path(),
                                                      QStringLiteral("dir/report.pdf"), 2);
    QCOMPARE(candidates.size(), 3);
    QCOMPARE(candidates.at(0), inbox.filePath(QStringLiteral("dir/report.pdf")));
    QCOMPARE(candidates.at(1), inbox.filePath(QStringLiteral("dir/report (1).pdf")));
    QCOMPARE(candidates.at(2), inbox.filePath(QStringLiteral("dir/report (2).pdf")));
}

void TestLan::taskIdMonotonic()
{
    using namespace miaolan::services::lan;
    const quint64 a = nextLanTaskId();
    const quint64 b = nextLanTaskId();
    QVERIFY(a > 0);
    QVERIFY(b > a);
}

void TestLan::parentPath()
{
    // QObject 有 parent() 成员，必须完整限定自由函数，否则被解析成成员调用。
    QCOMPARE(miaolan::path::parent(QStringLiteral("/a/b/c.txt")), QStringLiteral("/a/b"));
    QCOMPARE(miaolan::path::parent(QStringLiteral("C:/x/y.txt")), QStringLiteral("C:/x"));
    QCOMPARE(miaolan::path::parent(QStringLiteral("/root.txt")), QStringLiteral("/"));
    QCOMPARE(miaolan::path::parent(QStringLiteral("file.txt")), QString());
}

void TestLan::transferDefaults()
{
    using namespace miaolan::domain;
    LanTransfer task;
    QCOMPARE(task.speedBps, static_cast<qint64>(0));
    QCOMPARE(task.state, LanTransferState::Queued);
    QVERIFY(task.error.isEmpty());
}

void TestLan::unsafeRelPathRejected()
{
    using namespace miaolan::services::lan;
    // 目录穿越、绝对路径、盘符、NUL 均视为恶意，须拒绝；正常相对路径放行。
    QVERIFY(isUnsafeLanRelPath(QStringLiteral("../../etc/x")));
    QVERIFY(isUnsafeLanRelPath(QStringLiteral("dir/../../../secret")));
    QVERIFY(isUnsafeLanRelPath(QStringLiteral("/etc/passwd")));
    QVERIFY(isUnsafeLanRelPath(QStringLiteral("C:/Windows/x")));
    QVERIFY(isUnsafeLanRelPath(QString::fromUtf8("a/b\0c", 5)));
    QVERIFY(!isUnsafeLanRelPath(QStringLiteral("folder/sub/a.txt")));
    QVERIFY(!isUnsafeLanRelPath(QStringLiteral("报告 (1).pdf")));
}

void TestLan::inboxEscapeRejected()
{
    using namespace miaolan::services::lan;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString inbox = dir.path() + QStringLiteral("/inbox");
    QVERIFY(QDir().mkpath(inbox));

    QVERIFY(isLanPathInsideInbox(inbox, inbox + QStringLiteral("/a/b.txt")));
    // 纯文本层面越界（非规范化前缀比较）。
    QVERIFY(!isLanPathInsideInbox(inbox, dir.path() + QStringLiteral("/outside.txt")));

    // 接收箱内预置符号链接指向外部目录，目标经该链接落地须被拒绝。
    const QString outside = dir.path() + QStringLiteral("/outside");
    QVERIFY(QDir().mkpath(outside));
    const QString link = inbox + QStringLiteral("/link");
    QVERIFY(QFile::link(outside, link));
    QVERIFY(!isLanPathInsideInbox(inbox, link + QStringLiteral("/secret.txt")));
}

void TestLan::symlinkNotFollowed()
{
    using namespace miaolan::services::lan;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString root = dir.path();
    // 真实文件与真实目录。
    QFile real(root + QStringLiteral("/real.txt"));
    QVERIFY(real.open(QIODevice::WriteOnly));
    real.write("data");
    real.close();

    // 顶层符号链接指向目录：flatten 不应跟随它展开内部文件。
    const QString targetDir = root + QStringLiteral("/target");
    QVERIFY(QDir().mkpath(targetDir));
    QFile inner(targetDir + QStringLiteral("/secret.txt"));
    QVERIFY(inner.open(QIODevice::WriteOnly));
    inner.write("secret");
    inner.close();
    QVERIFY(QFile::link(targetDir, root + QStringLiteral("/linked_dir")));

    // 目录内同时放一个真实文件和一个符号链接文件：只应发送真实文件。
    QVERIFY(QDir().mkpath(root + QStringLiteral("/folder")));
    QFile kept(root + QStringLiteral("/folder/kept.txt"));
    QVERIFY(kept.open(QIODevice::WriteOnly));
    kept.write("kept");
    kept.close();
    QVERIFY(QFile::link(root + QStringLiteral("/real.txt"),
                        root + QStringLiteral("/folder/link_file.txt")));

    const QVector<LanFileSpec> specs = flattenLanPaths(QStringList()
                                                       << (root + QStringLiteral("/linked_dir"))
                                                       << (root + QStringLiteral("/folder")));
    bool sawKept = false;
    for (const LanFileSpec &spec : specs) {
        QVERIFY2(!spec.relPath.contains(QStringLiteral("linked_dir")), "不应跟随顶层符号链接");
        QVERIFY2(!spec.relPath.contains(QStringLiteral("link_file")), "不应跟随目录内符号链接");
        QVERIFY2(!spec.relPath.contains(QStringLiteral("secret.txt")), "不应发送符号链接目标内容");
        if (spec.relPath.contains(QStringLiteral("kept.txt"))) {
            sawKept = true;
        }
    }
    QVERIFY(sawKept); // 真实文件仍须正常发送，避免空集合让断言失效。
}

QTEST_GUILESS_MAIN(TestLan)
#include "test_lan.moc"
