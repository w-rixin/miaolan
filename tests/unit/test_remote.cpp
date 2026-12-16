#include "commands/RemoteController.h"
#include "domain/RemoteModels.h"
#include "services/remote/CredentialStore.h"
#include "services/remote/RemoteClient.h"
#include "services/remote/RemoteDav.h"
#include "services/remote/RemoteTransfer.h"
#include "services/settings/SettingsStore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextCodec>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

RemoteConnection makeConnection(const QString &name)
{
    RemoteConnection connection;
    connection.name = name;
    connection.protocol = RemoteProtocol::Ftp;
    connection.host = QStringLiteral("ftp.example.com");
    connection.username = QStringLiteral("user");
    connection.remotePath = QStringLiteral("/pub");
    return connection;
}

QStringList entryNames(const QVector<RemoteEntry> &entries)
{
    QStringList names;
    for (const RemoteEntry &entry : entries) {
        names.append(entry.name);
    }
    return names;
}

} // namespace

class TestRemote : public QObject
{
    Q_OBJECT

private slots:
    void protocolAndPaths();
    void connectionValidation();
    void connectionJson();
    void credentialStore();
    void controllerCrudAndPersistence();
    void controllerRollbackOnPersistFailure();
    void parseListing();
    void controllerRequestsFailFast();
    void actionsValidateAndFailFast();
    void transferRecursion();
    void webdavMultistatus();
};

void TestRemote::protocolAndPaths()
{
    QCOMPARE(remoteProtocolTitle(RemoteProtocol::Ftp), QStringLiteral("FTP"));
    QCOMPARE(remoteProtocolTitle(RemoteProtocol::Ftps), QStringLiteral("FTPS"));
    QCOMPARE(remoteProtocolTitle(RemoteProtocol::Sftp), QStringLiteral("SFTP"));
    QCOMPARE(remoteProtocolKey(RemoteProtocol::Sftp), QStringLiteral("sftp"));
    QCOMPARE(defaultRemotePort(RemoteProtocol::Ftp), 21);
    QCOMPARE(defaultRemotePort(RemoteProtocol::Ftps), 21);
    QCOMPARE(defaultRemotePort(RemoteProtocol::Sftp), 22);

    RemoteProtocol protocol = RemoteProtocol::Ftp;
    QVERIFY(remoteProtocolFromKey(QStringLiteral(" SFTP "), &protocol));
    QCOMPARE(static_cast<int>(protocol), static_cast<int>(RemoteProtocol::Sftp));
    QVERIFY(remoteProtocolFromKey(QStringLiteral("ftps"), &protocol));
    QVERIFY(remoteProtocolFromKey(QStringLiteral("webdav"), &protocol));
    QCOMPARE(static_cast<int>(protocol), static_cast<int>(RemoteProtocol::WebDav));
    QVERIFY(remoteProtocolFromKey(QStringLiteral("WebDAVS"), &protocol));
    QCOMPARE(static_cast<int>(protocol), static_cast<int>(RemoteProtocol::WebDavs));
    QVERIFY(!remoteProtocolFromKey(QStringLiteral("http"), &protocol));
    QVERIFY(!remoteProtocolFromKey(QStringLiteral("ftp"), nullptr));

    QCOMPARE(remoteProtocolTitle(RemoteProtocol::WebDav), QStringLiteral("WebDAV"));
    QCOMPARE(remoteProtocolTitle(RemoteProtocol::WebDavs), QStringLiteral("WebDAV (HTTPS)"));
    QCOMPARE(remoteProtocolKey(RemoteProtocol::WebDav), QStringLiteral("webdav"));
    QCOMPARE(remoteProtocolKey(RemoteProtocol::WebDavs), QStringLiteral("webdavs"));
    QCOMPARE(defaultRemotePort(RemoteProtocol::WebDav), 80);
    QCOMPARE(defaultRemotePort(RemoteProtocol::WebDavs), 443);
    QVERIFY(isWebDavProtocol(RemoteProtocol::WebDav));
    QVERIFY(isWebDavProtocol(RemoteProtocol::WebDavs));
    QVERIFY(!isWebDavProtocol(RemoteProtocol::Ftp));

    QString path;
    QString error;
    QVERIFY2(normalizeRemotePath(QStringLiteral(" docs//sub/ "), &path, &error), qPrintable(error));
    QCOMPARE(path, QStringLiteral("/docs/sub"));
    QVERIFY(normalizeRemotePath(QString(), &path, &error));
    QCOMPARE(path, QStringLiteral("/"));
    QVERIFY(normalizeRemotePath(QStringLiteral("///"), &path, &error));
    QCOMPARE(path, QStringLiteral("/"));
    QVERIFY(normalizeRemotePath(QStringLiteral("\\a\\b"), &path, &error));
    QCOMPARE(path, QStringLiteral("/a/b"));
    QVERIFY(!normalizeRemotePath(QStringLiteral("/a/../b"), &path, &error));
    QVERIFY(error.contains(QStringLiteral("..")));
    QVERIFY(!normalizeRemotePath(QStringLiteral("/a/./b"), &path, &error));
    QVERIFY(!normalizeRemotePath(QStringLiteral("/a\nb"), &path, &error));
    QVERIFY(!normalizeRemotePath(QStringLiteral("/") + QString(5000, QLatin1Char('a')), &path,
                                 &error));
    QVERIFY(!normalizeRemotePath(QStringLiteral("/a"), nullptr, &error));

    QVERIFY(isSafeRemoteName(QStringLiteral("file.txt")));
    QVERIFY(!isSafeRemoteName(QString()));
    QVERIFY(!isSafeRemoteName(QStringLiteral(".")));
    QVERIFY(!isSafeRemoteName(QStringLiteral("..")));
    QVERIFY(!isSafeRemoteName(QStringLiteral("a/b")));
    QVERIFY(!isSafeRemoteName(QStringLiteral("a\\b")));
    QVERIFY(!isSafeRemoteName(QStringLiteral("bad\nname")));

    QCOMPARE(joinRemotePath(QStringLiteral("/"), QStringLiteral("a")), QStringLiteral("/a"));
    QCOMPARE(joinRemotePath(QStringLiteral("/docs/"), QStringLiteral("a.txt")),
             QStringLiteral("/docs/a.txt"));
    QVERIFY(joinRemotePath(QStringLiteral("/docs"), QStringLiteral("../x")).isEmpty());
    QCOMPARE(parentRemotePath(QStringLiteral("/docs/sub")), QStringLiteral("/docs"));
    QCOMPARE(parentRemotePath(QStringLiteral("/docs")), QStringLiteral("/"));
    QCOMPARE(parentRemotePath(QStringLiteral("/")), QStringLiteral("/"));

    RemoteConnection connection = makeConnection(QStringLiteral("t"));
    connection.host = QStringLiteral("ftp.example.com");
    connection.port = 21;
    QCOMPARE(makeRemoteUrl(connection, QStringLiteral("/pub")),
             QStringLiteral("ftp://ftp.example.com/pub"));
    connection.protocol = RemoteProtocol::Ftps;
    connection.port = 2121;
    QCOMPARE(makeRemoteUrl(connection, QStringLiteral("/中文 目录")),
             QStringLiteral("ftps://ftp.example.com:2121/%E4%B8%AD%E6%96%87%20%E7%9B%AE%E5%BD%95"));
    connection.protocol = RemoteProtocol::WebDav;
    connection.port = 80;
    QCOMPARE(makeRemoteUrl(connection, QStringLiteral("/dav/docs")),
             QStringLiteral("http://ftp.example.com/dav/docs"));
    connection.protocol = RemoteProtocol::WebDavs;
    connection.port = 8443;
    QCOMPARE(makeRemoteUrl(connection, QStringLiteral("/dav")),
             QStringLiteral("https://ftp.example.com:8443/dav"));

    // 主机前缀带 WebDAV/HTTP(S) 方案时自动识别协议并采用默认端口。
    RemoteConnection davRaw = makeConnection(QStringLiteral("dav"));
    davRaw.host = QStringLiteral("https://dav.example.com/dav");
    davRaw.port = 0;
    RemoteConnection davNormalized;
    QVERIFY2(normalizeRemoteConnection(davRaw, &davNormalized, &error), qPrintable(error));
    QCOMPARE(static_cast<int>(davNormalized.protocol),
             static_cast<int>(RemoteProtocol::WebDavs));
    QCOMPARE(davNormalized.host, QStringLiteral("dav.example.com"));
    QCOMPARE(davNormalized.port, 443);
    davRaw.host = QStringLiteral("webdav://dav.example.com");
    davRaw.protocol = RemoteProtocol::WebDavs;
    QVERIFY2(normalizeRemoteConnection(davRaw, &davNormalized, &error), qPrintable(error));
    QCOMPARE(static_cast<int>(davNormalized.protocol),
             static_cast<int>(RemoteProtocol::WebDav));
    QCOMPARE(davNormalized.port, 80);
    connection.protocol = RemoteProtocol::Sftp;
    connection.port = 22;
    QCOMPARE(makeRemoteUrl(connection, QStringLiteral("/home/user")),
             QStringLiteral("sftp://ftp.example.com/home/user"));
    connection.host = QString();
    QVERIFY(makeRemoteUrl(connection, QStringLiteral("/")).isEmpty());
}

void TestRemote::connectionValidation()
{
    QString error;
    RemoteConnection normalized;
    QVERIFY2(normalizeRemoteConnection(makeConnection(QStringLiteral(" 公司 ")), &normalized,
                                       &error),
             qPrintable(error));
    QCOMPARE(normalized.name, QStringLiteral("公司"));
    QCOMPARE(normalized.port, 21);
    QCOMPARE(normalized.host, QStringLiteral("ftp.example.com"));
    QCOMPARE(normalized.remotePath, QStringLiteral("/pub"));
    QCOMPARE(normalized.encoding, QStringLiteral("UTF-8"));

    RemoteConnection raw = makeConnection(QStringLiteral("sftp"));
    raw.host = QStringLiteral("sftp://srv.example.com:2222/ignored");
    raw.protocol = RemoteProtocol::Ftp;
    raw.port = 0;
    raw.encoding = QStringLiteral("gbk");
    raw.remotePath = QStringLiteral("data/");
    QVERIFY2(normalizeRemoteConnection(raw, &normalized, &error), qPrintable(error));
    QCOMPARE(static_cast<int>(normalized.protocol), static_cast<int>(RemoteProtocol::Sftp));
    QCOMPARE(normalized.host, QStringLiteral("srv.example.com"));
    QCOMPARE(normalized.port, 2222);
    QCOMPARE(normalized.encoding, QStringLiteral("GB18030"));
    QCOMPARE(normalized.remotePath, QStringLiteral("/data"));

    raw = makeConnection(QStringLiteral("ipv6"));
    raw.host = QStringLiteral("[::1]:2200");
    raw.protocol = RemoteProtocol::Sftp;
    QVERIFY2(normalizeRemoteConnection(raw, &normalized, &error), qPrintable(error));
    QCOMPARE(normalized.host, QStringLiteral("::1"));
    QCOMPARE(normalized.port, 2200);

    raw = makeConnection(QStringLiteral("bare6"));
    raw.host = QStringLiteral("::1");
    raw.port = 22;
    QVERIFY2(normalizeRemoteConnection(raw, &normalized, &error), qPrintable(error));
    QCOMPARE(normalized.host, QStringLiteral("::1"));

    auto expectInvalid = [&](const RemoteConnection &candidate, const QString &message) {
        error.clear();
        RemoteConnection ignored;
        const bool ok = normalizeRemoteConnection(candidate, &ignored, &error);
        if (ok) {
            qWarning("expected invalid: %s", qPrintable(message));
        }
        return !ok && !error.isEmpty();
    };
    QVERIFY(expectInvalid(makeConnection(QString()), QStringLiteral("empty name")));
    QVERIFY(expectInvalid(makeConnection(QString(65, QLatin1Char('x'))),
                          QStringLiteral("long name")));
    QVERIFY(expectInvalid(makeConnection(QStringLiteral("bad\nname")),
                          QStringLiteral("control name")));

    RemoteConnection bad = makeConnection(QStringLiteral("h"));
    bad.host = QString();
    QVERIFY(expectInvalid(bad, QStringLiteral("empty host")));
    bad.host = QStringLiteral("bad host");
    QVERIFY(expectInvalid(bad, QStringLiteral("space host")));
    bad.host = QStringLiteral("user@host");
    QVERIFY(expectInvalid(bad, QStringLiteral("at host")));
    bad.host = QStringLiteral("host:abc");
    QVERIFY(expectInvalid(bad, QStringLiteral("non numeric port")));
    bad.host = QStringLiteral("[::1");
    QVERIFY(expectInvalid(bad, QStringLiteral("broken bracket")));
    bad = makeConnection(QStringLiteral("h"));
    bad.port = 70000;
    QVERIFY(expectInvalid(bad, QStringLiteral("port range")));
    bad = makeConnection(QStringLiteral("h"));
    bad.username = QStringLiteral("bad\tuser");
    QVERIFY(expectInvalid(bad, QStringLiteral("control user")));
    bad = makeConnection(QStringLiteral("h"));
    bad.remotePath = QStringLiteral("/a/../b");
    QVERIFY(expectInvalid(bad, QStringLiteral("dotdot path")));
    bad = makeConnection(QStringLiteral("h"));
    bad.encoding = QStringLiteral("latin1");
    QVERIFY(expectInvalid(bad, QStringLiteral("encoding")));
    bad = makeConnection(QStringLiteral("h"));
    bad.id = QStringLiteral("bad\nid");
    QVERIFY(expectInvalid(bad, QStringLiteral("control id")));
    bad = makeConnection(QStringLiteral("h"));
    QVERIFY(!normalizeRemoteConnection(bad, nullptr, &error));
}

void TestRemote::connectionJson()
{
    RemoteConnection connection = makeConnection(QStringLiteral("办公"));
    connection.id = QStringLiteral("id-1");
    connection.protocol = RemoteProtocol::Sftp;
    connection.port = 2222;
    connection.encoding = QStringLiteral("GB18030");
    const QJsonObject object = remoteConnectionToJson(connection);
    QCOMPARE(object.value(QStringLiteral("protocol")).toString(), QStringLiteral("sftp"));
    QCOMPARE(object.value(QStringLiteral("port")).toInt(), 2222);
    QCOMPARE(object.value(QStringLiteral("encoding")).toString(), QStringLiteral("GB18030"));

    RemoteConnection parsed;
    QString error;
    QVERIFY2(remoteConnectionFromJson(object, &parsed, &error), qPrintable(error));
    QCOMPARE(parsed.id, connection.id);
    QCOMPARE(parsed.name, connection.name);
    QCOMPARE(static_cast<int>(parsed.protocol), static_cast<int>(RemoteProtocol::Sftp));
    QCOMPARE(parsed.port, 2222);
    QCOMPARE(parsed.remotePath, QStringLiteral("/pub"));

    QJsonObject bad = object;
    bad.insert(QStringLiteral("name"), 5);
    error.clear();
    QVERIFY(!remoteConnectionFromJson(bad, &parsed, &error));
    QVERIFY(error.contains(QStringLiteral("类型错误")));

    bad = object;
    bad.insert(QStringLiteral("protocol"), QStringLiteral("http"));
    QVERIFY(!remoteConnectionFromJson(bad, &parsed, &error));
    QVERIFY(error.contains(QStringLiteral("未知的远程协议")));

    bad = object;
    bad.insert(QStringLiteral("port"), QStringLiteral("22"));
    QVERIFY(!remoteConnectionFromJson(bad, &parsed, &error));

    bad = object;
    bad.insert(QStringLiteral("port"), 70000);
    QVERIFY(!remoteConnectionFromJson(bad, &parsed, &error));

    bad = object;
    bad.insert(QStringLiteral("port"), 22.5);
    QVERIFY(!remoteConnectionFromJson(bad, &parsed, &error));

    QJsonObject minimal;
    minimal.insert(QStringLiteral("name"), QStringLiteral("旧数据"));
    minimal.insert(QStringLiteral("host"), QStringLiteral("h.example.com"));
    QVERIFY2(remoteConnectionFromJson(minimal, &parsed, &error), qPrintable(error));
    QCOMPARE(static_cast<int>(parsed.protocol), static_cast<int>(RemoteProtocol::Ftp));
    QCOMPARE(parsed.port, 21);
    QCOMPARE(parsed.remotePath, QStringLiteral("/"));
    QVERIFY(!remoteConnectionFromJson(object, nullptr, &error));
}

void TestRemote::credentialStore()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dataDir = temp.path() + QStringLiteral("/a/b/cred");
    CredentialStore store(dataDir);
    QVERIFY(store.isAvailable());
    QVERIFY(store.password(QStringLiteral("h"), QStringLiteral("u")).isEmpty());

    QString error;
    const QString secret = QStringLiteral("s3cr\\et-密码-123");
    QVERIFY2(store.setPassword(QStringLiteral("Host"), QStringLiteral("User"), secret, &error),
             qPrintable(error));
    QCOMPARE(store.password(QStringLiteral("host"), QStringLiteral("User")), secret);

    QFile file(dataDir + QStringLiteral("/credentials.dat"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray raw = file.readAll();
    file.close();
    QVERIFY(!raw.contains(QStringLiteral("密码").toUtf8()));
    QVERIFY(!raw.contains("s3cr"));
    const QJsonDocument doc = QJsonDocument::fromJson(raw);
    QVERIFY(doc.isObject());
    const QString cipher = doc.object().value(QStringLiteral("host@User")).toString();
    QVERIFY(!cipher.isEmpty());
    QVERIFY(cipher != secret);

    // 重启后同一密钥可解密。
    CredentialStore reopened(dataDir);
    QCOMPARE(reopened.password(QStringLiteral("HOST"), QStringLiteral(" User ")), secret);

    QVERIFY(store.removePassword(QStringLiteral("host"), QStringLiteral("User")));
    QVERIFY(store.password(QStringLiteral("host"), QStringLiteral("User")).isEmpty());
    QVERIFY(store.removePassword(QStringLiteral("host"), QStringLiteral("User")));

    QVERIFY(store.setPassword(QStringLiteral("h2"), QStringLiteral("u2"), QStringLiteral("abc")));
    QCOMPARE(store.password(QStringLiteral("h2"), QStringLiteral("u2")), QStringLiteral("abc"));

    // 密钥损坏时不可用且不抛出。
    QTemporaryDir other;
    QVERIFY(other.isValid());
    QDir().mkpath(other.path() + QStringLiteral("/cred"));
    QFile brokenKey(other.path() + QStringLiteral("/cred/.key"));
    QVERIFY(brokenKey.open(QIODevice::WriteOnly));
    brokenKey.write("short");
    brokenKey.close();
    CredentialStore broken(other.path() + QStringLiteral("/cred"));
    QVERIFY(!broken.isAvailable());
    error.clear();
    QVERIFY(!broken.setPassword(QStringLiteral("h"), QStringLiteral("u"), QStringLiteral("x"),
                                &error));
    QVERIFY(error.contains(QStringLiteral("密钥")));
}

void TestRemote::controllerCrudAndPersistence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    SettingsStore settings(configDir);
    QString error;
    QVERIFY2(settings.open(&error), qPrintable(error));

    RemoteController controller(&settings);
    QSignalSpy changedSpy(&controller, &RemoteController::connectionsChanged);
    controller.load();
    QVERIFY(changedSpy.count() >= 1);
    QVERIFY(controller.connections().isEmpty());

    QVERIFY2(controller.addConnection(makeConnection(QStringLiteral(" 主站点 ")),
                                      QStringLiteral("密码123"), &error),
             qPrintable(error));
    QCOMPARE(controller.connections().size(), 1);
    const QString firstId = controller.connections().at(0).id;
    QVERIFY(!firstId.isEmpty());
    QCOMPARE(controller.connections().at(0).name, QStringLiteral("主站点"));
    QCOMPARE(controller.passwordFor(firstId), QStringLiteral("密码123"));

    error.clear();
    QVERIFY(!controller.addConnection(makeConnection(QStringLiteral("主站点")), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("同名")));

    RemoteConnection bad = makeConnection(QStringLiteral("坏"));
    bad.host = QStringLiteral("bad host");
    error.clear();
    QVERIFY(!controller.addConnection(bad, QString(), &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(controller.connections().size(), 1);

    QVERIFY2(controller.addConnection(makeConnection(QStringLiteral("匿名站点")), QString(), &error),
             qPrintable(error));
    QCOMPARE(controller.connections().size(), 2);

    RemoteConnection renamed = makeConnection(QStringLiteral("主站点-新"));
    renamed.id = firstId;
    renamed.protocol = RemoteProtocol::Sftp;
    renamed.host = QStringLiteral("sftp.example.com");
    renamed.port = 2222;
    error.clear();
    QVERIFY2(controller.updateConnection(renamed, QString(), true, &error), qPrintable(error));
    QCOMPARE(controller.connections().size(), 2);
    QCOMPARE(controller.connections().at(0).name, QStringLiteral("主站点-新"));
    QCOMPARE(controller.connections().at(0).port, 2222);
    QCOMPARE(controller.passwordFor(firstId), QStringLiteral("密码123"));

    error = QStringLiteral("stale");
    QVERIFY2(controller.updateConnection(renamed, QString(), true, &error), qPrintable(error));
    QVERIFY(error.isEmpty());
    QVERIFY(controller.updateConnection(renamed, QStringLiteral("新密码"), true, &error));
    QCOMPARE(controller.passwordFor(firstId), QStringLiteral("新密码"));
    QVERIFY(controller.updateConnection(renamed, QString(), false, &error));
    QVERIFY(controller.passwordFor(firstId).isEmpty());

    RemoteConnection duplicate = makeConnection(QStringLiteral("匿名站点"));
    duplicate.id = firstId;
    error.clear();
    QVERIFY(!controller.updateConnection(duplicate, QString(), true, &error));
    QVERIFY(error.contains(QStringLiteral("同名")));
    error.clear();
    duplicate.name = QStringLiteral("无此连接");
    duplicate.id = QStringLiteral("missing-id");
    QVERIFY(!controller.updateConnection(duplicate, QString(), true, &error));
    QVERIFY(error.contains(QStringLiteral("未找到")));

    // 跨重启保留配置。
    SettingsStore settings2(configDir);
    QVERIFY(settings2.open(&error));
    RemoteController controller2(&settings2);
    controller2.load();
    QCOMPARE(controller2.connections().size(), 2);
    QCOMPARE(controller2.connections().at(0).name, QStringLiteral("主站点-新"));
    QCOMPARE(controller2.connections().at(0).encoding, QStringLiteral("UTF-8"));

    QVERIFY(controller2.updateConnection(renamed, QStringLiteral("持久密码"), true, &error));
    SettingsStore settings3(configDir);
    QVERIFY(settings3.open(&error));
    RemoteController controller3(&settings3);
    controller3.load();
    QCOMPARE(controller3.passwordFor(firstId), QStringLiteral("持久密码"));
    QVERIFY(controller3.clearPassword(firstId, &error));
    QVERIFY(controller3.passwordFor(firstId).isEmpty());
    error.clear();
    QVERIFY(!controller3.clearPassword(QStringLiteral("missing"), &error));
    QVERIFY(error.contains(QStringLiteral("未找到")));

    QVERIFY(controller3.removeConnection(firstId, &error));
    QCOMPARE(controller3.connections().size(), 1);
    QCOMPARE(controller3.connections().at(0).name, QStringLiteral("匿名站点"));
    error.clear();
    QVERIFY(!controller3.removeConnection(firstId, &error));
    QVERIFY(error.contains(QStringLiteral("未找到")));
    error.clear();
    QVERIFY(!controller3.updateConnection(renamed, QString(), true, &error));

    RemoteController noSettings(nullptr);
    error.clear();
    QVERIFY(!noSettings.addConnection(makeConnection(QStringLiteral("X")), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("配置不可用")));

    QSignalSpy spy(&controller3, &RemoteController::connectionsChanged);
    const int before = spy.count();
    QVERIFY(controller3.removeConnection(controller3.connections().at(0).id, &error));
    QCOMPARE(spy.count(), before + 1);
    QVERIFY(controller3.connections().isEmpty());
}

void TestRemote::controllerRollbackOnPersistFailure()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    SettingsStore settings(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(settings.open(&error));
    RemoteController controller(&settings);
    controller.load();
    QVERIFY(controller.addConnection(makeConnection(QStringLiteral("保留")), QString(), &error));
    const int beforeCount = controller.connections().size();
    const QString beforeName = controller.connections().at(0).name;
    const QString beforeValue =
        QString::fromUtf8(QJsonDocument(settings.value(QStringLiteral("remote/connections")).toArray())
                              .toJson(QJsonDocument::Compact));

    QVERIFY(QFile::remove(settings.filePath()));
    QVERIFY(QDir().mkpath(settings.filePath()));

    error.clear();
    QVERIFY(!controller.addConnection(makeConnection(QStringLiteral("新")), QString(), &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(controller.connections().size(), beforeCount);
    QCOMPARE(controller.connections().at(0).name, beforeName);
    QCOMPARE(QString::fromUtf8(QJsonDocument(settings.value(QStringLiteral("remote/connections"))
                                                 .toArray())
                                   .toJson(QJsonDocument::Compact)),
             beforeValue);

    RemoteConnection renamed = makeConnection(QStringLiteral("改名"));
    renamed.id = controller.connections().at(0).id;
    QVERIFY(!controller.updateConnection(renamed, QString(), true, &error));
    QCOMPARE(controller.connections().at(0).name, beforeName);
    QVERIFY(!controller.removeConnection(renamed.id, &error));
    QCOMPARE(controller.connections().size(), beforeCount);
}

void TestRemote::parseListing()
{
    QByteArray mlsd;
    mlsd += "type=dir;modify=20240102030405; docs\r\n";
    mlsd += "type=file;size=1234;modify=20240203040506; report.pdf\r\n";
    mlsd += "type=cdir; .\r\n";
    mlsd += "type=pdir; ..\r\n";
    mlsd += "garbage line without facts\r\n";
    const QVector<RemoteEntry> fromMlsd = RemoteClient::parseListing(mlsd, QStringLiteral("UTF-8"));
    QCOMPARE(entryNames(fromMlsd), QStringList({QStringLiteral("docs"),
                                                QStringLiteral("report.pdf")}));
    QVERIFY(fromMlsd.at(0).isDir);
    QCOMPARE(fromMlsd.at(0).size, 0);
    QVERIFY(!fromMlsd.at(1).isDir);
    QCOMPARE(fromMlsd.at(1).size, 1234);
    QVERIFY(fromMlsd.at(1).mtime > 0);

    QByteArray unixList;
    unixList += "drwxr-xr-x    2 1000     1000         4096 Aug 12 12:00 folder\r\n";
    unixList += "-rw-r--r--    1 1000     1000          512 Aug 12 11:59 notes.txt\r\n";
    unixList += "lrwxrwxrwx    1 1000     1000           10 Jan  2  2023 link -> target\r\n";
    unixList += "total 12\r\n";
    const QVector<RemoteEntry> fromUnix = RemoteClient::parseListing(unixList, QStringLiteral("UTF-8"));
    QCOMPARE(entryNames(fromUnix),
             QStringList({QStringLiteral("folder"), QStringLiteral("notes.txt"),
                          QStringLiteral("link")}));
    QVERIFY(fromUnix.at(0).isDir);
    QVERIFY(!fromUnix.at(2).isDir);
    QCOMPARE(fromUnix.at(1).size, 512);

    QByteArray dosList;
    dosList += "08-12-24  03:04PM       <DIR>          Photos\r\n";
    dosList += "08-12-24  03:05PM                  1234 readme.txt\r\n";
    dosList += "01-02-23  12:00AM               <DIR>          Old\r\n";
    const QVector<RemoteEntry> fromDos = RemoteClient::parseListing(dosList, QStringLiteral("UTF-8"));
    QCOMPARE(entryNames(fromDos),
             QStringList({QStringLiteral("Photos"), QStringLiteral("readme.txt"),
                          QStringLiteral("Old")}));
    QVERIFY(fromDos.at(0).isDir);
    QVERIFY(!fromDos.at(1).isDir);
    QCOMPARE(fromDos.at(1).size, 1234);

    QTextCodec *codec = QTextCodec::codecForName("GB18030");
    QVERIFY(codec != nullptr);
    const QByteArray gbkLine =
        codec->fromUnicode(QStringLiteral("type=file;size=9;modify=20240102030405;测试 文件.txt\r\n"));
    QCOMPARE(entryNames(RemoteClient::parseListing(gbkLine, QStringLiteral("GB18030"))),
             QStringList({QStringLiteral("测试 文件.txt")}));

    QVERIFY(RemoteClient::parseListing(QByteArray(), QStringLiteral("UTF-8")).isEmpty());
}

void TestRemote::controllerRequestsFailFast()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    SettingsStore settings(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(settings.open(&error));
    RemoteController controller(&settings);
    controller.load();
    QVERIFY(controller.addConnection(makeConnection(QStringLiteral("站点")), QString(), &error));
    const QString id = controller.connections().at(0).id;

    QSignalSpy listSpy(&controller, &RemoteController::listFinished);
    const quint64 listId = controller.listRemote(QStringLiteral("missing"), QStringLiteral("/"));
    QTRY_COMPARE(listSpy.count(), 1);
    QCOMPARE(listSpy.at(0).at(0).toULongLong(), listId);
    QCOMPARE(listSpy.at(0).at(4).toBool(), false);
    QVERIFY(listSpy.at(0).at(5).toString().contains(QStringLiteral("未找到")));

    listSpy.clear();
    const quint64 badPathId = controller.listRemote(id, QStringLiteral("/a/../b"));
    QTRY_COMPARE(listSpy.count(), 1);
    QCOMPARE(listSpy.at(0).at(0).toULongLong(), badPathId);
    QVERIFY(listSpy.at(0).at(5).toString().contains(QStringLiteral("..")));

    QSignalSpy transferSpy(&controller, &RemoteController::transferFinished);
    const quint64 downloadId =
        controller.downloadRemote(id, QStringList(), temp.path());
    QTRY_COMPARE(transferSpy.count(), 1);
    QCOMPARE(transferSpy.at(0).at(0).toULongLong(), downloadId);
    QCOMPARE(transferSpy.at(0).at(3).toBool(), false);
    QVERIFY(transferSpy.at(0).at(4).toString().contains(QStringLiteral("未选择")));

    transferSpy.clear();
    const quint64 downloadUnknown =
        controller.downloadRemote(QStringLiteral("missing"), QStringList{QStringLiteral("/a.txt")},
                                  temp.path());
    QTRY_COMPARE(transferSpy.count(), 1);
    QVERIFY(transferSpy.at(0).at(4).toString().contains(QStringLiteral("未找到")));
    Q_UNUSED(downloadUnknown);

    transferSpy.clear();
    const quint64 downloadDir = controller.downloadRemote(
        id, QStringList{QStringLiteral("/a.txt")}, temp.path() + QStringLiteral("/missing-dir"));
    QTRY_COMPARE(transferSpy.count(), 1);
    QVERIFY(transferSpy.at(0).at(4).toString().contains(QStringLiteral("本地目录")));
    Q_UNUSED(downloadDir);

    transferSpy.clear();
    const quint64 uploadId = controller.uploadRemote(
        id, QStringList{temp.path() + QStringLiteral("/no-such-file.txt")}, QStringLiteral("/pub"));
    QTRY_COMPARE(transferSpy.count(), 1);
    QCOMPARE(transferSpy.at(0).at(0).toULongLong(), uploadId);
    QCOMPARE(transferSpy.at(0).at(3).toBool(), false);
    QVERIFY(transferSpy.at(0).at(4).toString().contains(QStringLiteral("本地文件不存在")));

    QVERIFY(!controller.isBusy());
}

void TestRemote::actionsValidateAndFailFast()
{
    // 客户端参数校验：不触网即返回中文错误。
    RemoteConnection broken = makeConnection(QStringLiteral("broken"));
    broken.host.clear();
    QString error;
    QVERIFY(!RemoteClient::makeDirectory(broken, QStringLiteral("/a"), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("主机")));
    error.clear();
    QVERIFY(!RemoteClient::renameEntry(broken, QStringLiteral("/a"), QStringLiteral("/b"), QString(),
                                       &error));
    QVERIFY(error.contains(QStringLiteral("主机")));
    error.clear();
    QVERIFY(!RemoteClient::removeEntry(broken, QStringLiteral("/a"), false, QString(), &error));
    QVERIFY(error.contains(QStringLiteral("主机")));

    RemoteConnection ftp = makeConnection(QStringLiteral("ftp"));
    error.clear();
    QVERIFY(!RemoteClient::makeDirectory(ftp, QStringLiteral("/"), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("根目录")));
    error.clear();
    QVERIFY(!RemoteClient::makeDirectory(ftp, QStringLiteral("/a/../b"), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("..")));
    error.clear();
    QVERIFY(!RemoteClient::renameEntry(ftp, QStringLiteral("/"), QStringLiteral("/b"), QString(),
                                       &error));
    QVERIFY(error.contains(QStringLiteral("根目录")));
    error.clear();
    QVERIFY(!RemoteClient::renameEntry(ftp, QStringLiteral("/a"), QStringLiteral("/a"), QString(),
                                       &error));
    QVERIFY(error.contains(QStringLiteral("相同")));
    error.clear();
    QVERIFY(!RemoteClient::removeEntry(ftp, QStringLiteral("/"), true, QString(), &error));
    QVERIFY(error.contains(QStringLiteral("根目录")));

    RemoteConnection sftp = makeConnection(QStringLiteral("sftp"));
    sftp.protocol = RemoteProtocol::Sftp;
    sftp.username.clear();
    error.clear();
    QVERIFY(!RemoteClient::makeDirectory(sftp, QStringLiteral("/a"), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("用户名")));

    // 控制器参数校验：经 transferFinished 异步报告错误。
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    SettingsStore settings(temp.path() + QStringLiteral("/cfg"));
    QVERIFY(settings.open(&error));
    RemoteController controller(&settings);
    controller.load();
    QVERIFY(controller.addConnection(makeConnection(QStringLiteral("站点")), QString(), &error));
    const QString id = controller.connections().at(0).id;
    QSignalSpy spy(&controller, &RemoteController::transferFinished);

    const quint64 missingId = controller.makeRemoteDirectory(QStringLiteral("missing"),
                                                             QStringLiteral("/pub"),
                                                             QStringLiteral("newdir"));
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toULongLong(), missingId);
    QCOMPARE(spy.at(0).at(3).toBool(), false);
    QVERIFY(spy.at(0).at(4).toString().contains(QStringLiteral("未找到")));

    spy.clear();
    controller.makeRemoteDirectory(id, QStringLiteral("/pub"), QStringLiteral("../evil"));
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(4).toString().contains(QStringLiteral("文件夹名称无效")));

    spy.clear();
    controller.makeRemoteDirectory(id, QStringLiteral("/a/../b"), QStringLiteral("ok"));
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(4).toString().contains(QStringLiteral("..")));

    spy.clear();
    controller.renameRemoteEntry(id, QStringLiteral("/"), QStringLiteral("x"));
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(4).toString().contains(QStringLiteral("根目录")));

    spy.clear();
    controller.renameRemoteEntry(id, QStringLiteral("/pub/a.txt"), QStringLiteral("a.txt"));
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(4).toString().contains(QStringLiteral("相同")));

    spy.clear();
    controller.renameRemoteEntry(id, QStringLiteral("/pub/a.txt"), QStringLiteral("bad/name"));
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(4).toString().contains(QStringLiteral("名称无效")));

    spy.clear();
    controller.deleteRemoteEntries(id, QStringList(), QStringList());
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(4).toString().contains(QStringLiteral("未选择")));

    spy.clear();
    controller.deleteRemoteEntries(id, QStringList{QStringLiteral("/a.txt")},
                                   QStringList{QStringLiteral("/")});
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(4).toString().contains(QStringLiteral("根目录")));

    QVERIFY(!controller.isBusy());
}

void TestRemote::transferRecursion()
{
    // 用内存远程目录树验证递归上传/下载、进度标签与失败计数。
    const QMap<QString, QVector<RemoteEntry>> tree = {
        {QStringLiteral("/"),
         QVector<RemoteEntry>{{QStringLiteral("docs"), true, 0, 0},
                              {QStringLiteral("top.txt"), false, 3, 0}}},
        {QStringLiteral("/docs"),
         QVector<RemoteEntry>{{QStringLiteral("a.txt"), false, 2, 0},
                              {QStringLiteral("sub"), true, 0, 0}}},
        {QStringLiteral("/docs/sub"),
         QVector<RemoteEntry>{{QStringLiteral("b.txt"), false, 2, 0}}},
    };
    RemoteTransferOps ops;
    ops.list = [tree](const RemoteConnection &, const QString &path, const QString &,
                      QVector<RemoteEntry> *out, QString *error) {
        const auto it = tree.constFind(path);
        if (it == tree.constEnd()) {
            if (error) {
                *error = QStringLiteral("无此目录：%1").arg(path);
            }
            return false;
        }
        *out = it.value();
        return true;
    };
    bool failB = false;
    ops.download = [&failB](const RemoteConnection &, const QString &remotePath,
                            const QString &localPath, const QString &, bool,
                            const RemoteProgressFn &progress, QString *error) {
        if ((failB && remotePath.endsWith(QStringLiteral("b.txt")))
            || remotePath.endsWith(QStringLiteral("ghost"))) {
            if (error) {
                *error = QStringLiteral("下载失败项：%1").arg(remotePath);
            }
            return false;
        }
        QFile file(localPath);
        if (!file.open(QIODevice::WriteOnly)) {
            return false;
        }
        const QByteArray data = remotePath.toUtf8();
        file.write(data);
        file.close();
        if (progress) {
            progress(data.size(), data.size());
        }
        return true;
    };
    QMap<QString, QByteArray> uploaded;
    QSet<QString> madeDirs;
    ops.upload = [&uploaded](const RemoteConnection &, const QString &localPath,
                             const QString &remotePath, const QString &, bool,
                             const RemoteProgressFn &, QString *) {
        QFile file(localPath);
        if (!file.open(QIODevice::ReadOnly)) {
            return false;
        }
        uploaded.insert(remotePath, file.readAll());
        return true;
    };
    ops.makeDirectory = [&madeDirs](const RemoteConnection &, const QString &remotePath,
                                    const QString &, QString *error) {
        if (remotePath.contains(QStringLiteral("forbidden"))) {
            if (error) {
                *error = QStringLiteral("拒绝创建：%1").arg(remotePath);
            }
            return false;
        }
        madeDirs.insert(remotePath);
        return true;
    };

    const RemoteConnection conn = makeConnection(QStringLiteral("fake"));
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString outDir = temp.path() + QStringLiteral("/out");
    QVERIFY(QDir().mkpath(outDir));

    // lookup：目录、文件与不存在的路径。
    RemoteEntry entry;
    bool found = false;
    QString error;
    QVERIFY(RemoteTransfer::lookup(conn, QString(), QStringLiteral("/docs"), ops, &entry, &found,
                                   &error));
    QVERIFY(found);
    QVERIFY(entry.isDir);
    QVERIFY(RemoteTransfer::lookup(conn, QString(), QStringLiteral("/docs/sub/b.txt"), ops, &entry,
                                   &found, &error));
    QVERIFY(found);
    QVERIFY(!entry.isDir);
    QCOMPARE(entry.size, qint64(2));
    QVERIFY(RemoteTransfer::lookup(conn, QString(), QStringLiteral("/docs/ghost"), ops, &entry,
                                   &found, &error));
    QVERIFY(!found);

    // 递归下载目录：成功、进度标签与目录/文件计数。
    QStringList progressLabels;
    QString lastLabel;
    auto progress = [&](qint64, qint64, const QString &label) {
        lastLabel = label;
        if (!progressLabels.contains(label)) {
            progressLabels.append(label);
        }
    };
    RemoteTransferReport report;
    QVERIFY(RemoteTransfer::download(conn, QString(), QStringLiteral("/docs"), outDir, true,
                                     progress, &report, ops));
    QCOMPARE(report.files, 2);
    QCOMPARE(report.directories, 2);
    QCOMPARE(report.failed, 0);
    QVERIFY(QFileInfo::exists(outDir + QStringLiteral("/docs/a.txt")));
    QVERIFY(QFileInfo::exists(outDir + QStringLiteral("/docs/sub/b.txt")));
    QVERIFY(progressLabels.contains(QStringLiteral("docs/a.txt")));
    QVERIFY(progressLabels.contains(QStringLiteral("docs/sub/b.txt")));

    // 单文件下载。
    RemoteTransferReport fileReport;
    QVERIFY(RemoteTransfer::download(conn, QString(), QStringLiteral("/top.txt"), outDir, true,
                                     progress, &fileReport, ops));
    QCOMPARE(fileReport.files, 1);
    QCOMPARE(fileReport.directories, 0);
    QVERIFY(QFileInfo::exists(outDir + QStringLiteral("/top.txt")));

    // 根目录与非法路径被拒绝；子项失败计数且不中断其他文件。
    RemoteTransferReport badReport;
    QVERIFY(!RemoteTransfer::download(conn, QString(), QStringLiteral("/"), outDir, true,
                                      progress, &badReport, ops));
    QCOMPARE(badReport.failed, 1);
    QVERIFY(!RemoteTransfer::download(conn, QString(), QStringLiteral("/docs/../x"), outDir, true,
                                      progress, &badReport, ops));
    QCOMPARE(badReport.failed, 2);

    RemoteTransferReport failReport;
    const QString outDir2 = temp.path() + QStringLiteral("/out2");
    QVERIFY(QDir().mkpath(outDir2));
    failB = true;
    QVERIFY(!RemoteTransfer::download(conn, QString(), QStringLiteral("/docs"), outDir2, true,
                                      progress, &failReport, ops));
    failB = false;
    QCOMPARE(failReport.files, 1);
    QCOMPARE(failReport.failed, 1);
    QVERIFY(failReport.firstError.contains(QStringLiteral("b.txt")));
    QVERIFY(QFileInfo::exists(outDir2 + QStringLiteral("/docs/a.txt")));

    // 不存在的远程路径按文件处理并记录下载错误。
    RemoteTransferReport ghostReport;
    QVERIFY(!RemoteTransfer::download(conn, QString(), QStringLiteral("/docs/ghost"), outDir, true,
                                      progress, &ghostReport, ops));
    QCOMPARE(ghostReport.failed, 1);

    // 递归上传目录：创建远程目录并逐个上传文件。
    const QString srcDir = temp.path() + QStringLiteral("/src");
    QVERIFY(QDir().mkpath(srcDir + QStringLiteral("/sub")));
    QFile f1(srcDir + QStringLiteral("/f1.txt"));
    QVERIFY(f1.open(QIODevice::WriteOnly));
    f1.write("one");
    f1.close();
    QFile f2(srcDir + QStringLiteral("/sub/f2.txt"));
    QVERIFY(f2.open(QIODevice::WriteOnly));
    f2.write("two");
    f2.close();
    RemoteTransferReport uploadReport;
    QVERIFY(RemoteTransfer::upload(conn, QString(), srcDir, QStringLiteral("/dest"), true,
                                   progress, &uploadReport, ops));
    QCOMPARE(uploadReport.directories, 2);
    QCOMPARE(uploadReport.files, 2);
    QCOMPARE(uploadReport.failed, 0);
    QVERIFY(madeDirs.contains(QStringLiteral("/dest/src")));
    QVERIFY(madeDirs.contains(QStringLiteral("/dest/src/sub")));
    QCOMPARE(uploaded.value(QStringLiteral("/dest/src/f1.txt")), QByteArray("one"));
    QCOMPARE(uploaded.value(QStringLiteral("/dest/src/sub/f2.txt")), QByteArray("two"));

    // 单文件上传。
    RemoteTransferReport singleUpload;
    QVERIFY(RemoteTransfer::upload(conn, QString(), srcDir + QStringLiteral("/f1.txt"),
                                   QStringLiteral("/dest"), true, progress, &singleUpload, ops));
    QCOMPARE(singleUpload.files, 1);
    QVERIFY(uploaded.contains(QStringLiteral("/dest/f1.txt")));

    // 远程建目录失败：记录失败并停止该子树。
    RemoteTransferReport forbidden;
    QVERIFY(!RemoteTransfer::upload(conn, QString(), srcDir, QStringLiteral("/forbidden"), true,
                                    progress, &forbidden, ops));
    QCOMPARE(forbidden.failed, 1);
    QVERIFY(forbidden.firstError.contains(QStringLiteral("forbidden")));

    // 上传不存在路径与远程非法目标。
    RemoteTransferReport invalid;
    QVERIFY(!RemoteTransfer::upload(conn, QString(), temp.path() + QStringLiteral("/nope"),
                                    QStringLiteral("/dest"), true, progress, &invalid, ops));
    QCOMPARE(invalid.failed, 1);
    QVERIFY(!RemoteTransfer::upload(conn, QString(), srcDir + QStringLiteral("/f1.txt"),
                                    QStringLiteral("/a/../b"), true, progress, &invalid, ops));
    QCOMPARE(invalid.failed, 2);

    // 客户端断点续传/进度参数校验：不触网即返回中文错误。
    RemoteConnection broken = makeConnection(QStringLiteral("broken"));
    broken.host.clear();
    error.clear();
    QVERIFY(!RemoteClient::download(broken, QStringLiteral("/a.txt"),
                                    temp.path() + QStringLiteral("/x"), QString(), &error, true));
    QVERIFY(error.contains(QStringLiteral("主机")));
    error.clear();
    QVERIFY(!RemoteClient::upload(broken, srcDir + QStringLiteral("/f1.txt"),
                                  QStringLiteral("/a.txt"), QString(), &error, true));
    QVERIFY(error.contains(QStringLiteral("主机")));
    error.clear();
    QVERIFY(!RemoteClient::upload(conn, temp.path() + QStringLiteral("/nope.txt"),
                                  QStringLiteral("/a.txt"), QString(), &error, true));
    QVERIFY(error.contains(QStringLiteral("本地文件不存在")));
    error.clear();
    QVERIFY(!RemoteClient::download(conn, QStringLiteral("/a/../b"),
                                    temp.path() + QStringLiteral("/x"), QString(), &error, true));
    QVERIFY(error.contains(QStringLiteral("..")));

    // 远程↔远程复制的参数校验（异步报错）。
    SettingsStore settings(temp.path() + QStringLiteral("/cfg"));
    QVERIFY(settings.open(&error));
    RemoteController controller(&settings);
    controller.load();
    QVERIFY(controller.addConnection(makeConnection(QStringLiteral("源")), QString(), &error));
    QVERIFY(controller.addConnection(makeConnection(QStringLiteral("目标")), QString(), &error));
    const QString firstId = controller.connections().at(0).id;
    const QString secondId = controller.connections().at(1).id;
    QSignalSpy copySpy(&controller, &RemoteController::transferFinished);
    controller.copyRemoteEntries(QStringLiteral("missing"), QStringList{QStringLiteral("/a")},
                                 secondId, QStringLiteral("/pub"));
    QTRY_COMPARE(copySpy.count(), 1);
    QVERIFY(copySpy.at(0).at(4).toString().contains(QStringLiteral("未找到")));
    copySpy.clear();
    controller.copyRemoteEntries(firstId, QStringList(), secondId, QStringLiteral("/pub"));
    QTRY_COMPARE(copySpy.count(), 1);
    QVERIFY(copySpy.at(0).at(4).toString().contains(QStringLiteral("未选择")));
    copySpy.clear();
    controller.copyRemoteEntries(firstId, QStringList{QStringLiteral("/")}, secondId,
                                 QStringLiteral("/pub"));
    QTRY_COMPARE(copySpy.count(), 1);
    QVERIFY(copySpy.at(0).at(4).toString().contains(QStringLiteral("无效")));
    copySpy.clear();
    controller.copyRemoteEntries(firstId, QStringList{QStringLiteral("/a.txt")}, secondId,
                                 QStringLiteral("/a/../b"));
    QTRY_COMPARE(copySpy.count(), 1);
    QVERIFY(copySpy.at(0).at(4).toString().contains(QStringLiteral("..")));
    QVERIFY(!controller.isBusy());
}

void TestRemote::webdavMultistatus()
{
    const QByteArray xml = R"XML(<?xml version="1.0" encoding="utf-8"?>
<d:multistatus xmlns:d="DAV:">
  <d:response>
    <d:href>/dav/</d:href>
    <d:propstat><d:prop><d:resourcetype><d:collection/></d:resourcetype></d:prop>
      <d:status>HTTP/1.1 200 OK</d:status></d:propstat>
  </d:response>
  <d:response>
    <d:href>/dav/docs/</d:href>
    <d:propstat><d:prop><d:resourcetype><d:collection/></d:resourcetype></d:prop>
      <d:status>HTTP/1.1 200 OK</d:status></d:propstat>
  </d:response>
  <d:response>
    <d:href>/dav/%E6%96%87%E4%BB%B6.txt</d:href>
    <d:propstat><d:prop><d:resourcetype/>
      <d:getcontentlength>12</d:getcontentlength>
      <d:getlastmodified>Wed, 16 Dec 2026 06:00:00 GMT</d:getlastmodified>
      </d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat>
  </d:response>
  <d:response>
    <d:href>http://dav.example.com/dav/remote%20file.bin</d:href>
    <d:propstat><d:prop><d:resourcetype/><d:getcontentlength>99</d:getcontentlength>
      </d:prop><d:status>HTTP/1.1 404 Not Found</d:status></d:propstat>
    <d:propstat><d:prop><d:resourcetype/><d:getcontentlength>100</d:getcontentlength>
      </d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat>
  </d:response>
</d:multistatus>)XML";

    const QVector<RemoteEntry> entries = RemoteDav::parseMultistatus(xml, QStringLiteral("/dav"));
    QCOMPARE(entries.size(), 3);
    QCOMPARE(entries.at(0).name, QStringLiteral("docs"));
    QVERIFY(entries.at(0).isDir);
    QCOMPARE(entries.at(1).name, QStringLiteral("文件.txt"));
    QVERIFY(!entries.at(1).isDir);
    QCOMPARE(entries.at(1).size, qint64(12));
    const qint64 expectedMtime =
        QDateTime(QDate(2026, 12, 16), QTime(6, 0, 0), Qt::UTC).toSecsSinceEpoch();
    QCOMPARE(entries.at(1).mtime, expectedMtime);
    QCOMPARE(entries.at(2).name, QStringLiteral("remote file.bin"));
    QCOMPARE(entries.at(2).size, qint64(100));

    // 非 2xx propstat 不覆盖 200 的属性；根目录请求跳过父级条目。
    QCOMPARE(RemoteDav::parseMultistatus(xml, QStringLiteral("/dav/docs")).size(), 3);
    QVERIFY(RemoteDav::parseMultistatus(QByteArray(), QStringLiteral("/dav")).isEmpty());
    QVERIFY(RemoteDav::parseMultistatus("not xml", QStringLiteral("/dav")).isEmpty());

    // WebDAV 客户端参数校验：坏主机不触网即返回中文错误。
    RemoteConnection broken = makeConnection(QStringLiteral("broken"));
    broken.protocol = RemoteProtocol::WebDav;
    broken.host.clear();
    QVector<RemoteEntry> out;
    QString error;
    QVERIFY(!RemoteDav::list(broken, QStringLiteral("/dav"), QString(), &out, &error));
    QVERIFY(error.contains(QStringLiteral("主机")));
    error.clear();
    QVERIFY(!RemoteDav::makeDirectory(broken, QStringLiteral("/dav/x"), QString(), &error));
    QVERIFY(error.contains(QStringLiteral("主机")));
}

QTEST_GUILESS_MAIN(TestRemote)
#include "test_remote.moc"
