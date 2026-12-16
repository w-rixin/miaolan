#include "services/remote/CredentialStore.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QSaveFile>

#include <openssl/evp.h>
#include <openssl/rand.h>

namespace miaolan {
namespace services {
namespace {

QString entryKey(const QString &host, const QString &username)
{
    return host.trimmed().toLower() + QStringLiteral("@") + username.trimmed();
}

} // namespace

CredentialStore::CredentialStore(const QString &dataDir, QObject *parent)
    : QObject(parent), m_dataDir(dataDir)
{
    loadKey();
}

CredentialStore::~CredentialStore() = default;

bool CredentialStore::isAvailable() const
{
    return m_key.size() == 32;
}

bool CredentialStore::loadKey()
{
    const QString keyPath = m_dataDir + QStringLiteral("/.key");
    QFile file(keyPath);
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly)) {
            return false;
        }
        m_key = file.readAll();
        return m_key.size() == 32;
    }
    if (m_dataDir.isEmpty() || !QDir().mkpath(m_dataDir)) {
        return false;
    }

    QByteArray key(32, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char *>(key.data()), key.size()) != 1) {
        return false;
    }
    QSaveFile out(keyPath);
    if (!out.open(QIODevice::WriteOnly) || out.write(key) != key.size() || !out.commit()) {
        return false;
    }
    QFile::setPermissions(keyPath, QFile::ReadOwner | QFile::WriteOwner);
    m_key = key;
    return true;
}

QJsonObject CredentialStore::readMap() const
{
    QMutexLocker locker(&m_mutex);
    QFile file(m_dataDir + QStringLiteral("/credentials.dat"));
    if (!file.open(QIODevice::ReadOnly)) {
        return QJsonObject();
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    return doc.isObject() ? doc.object() : QJsonObject();
}

bool CredentialStore::writeMap(const QJsonObject &map) const
{
    QMutexLocker locker(&m_mutex);
    if (m_dataDir.isEmpty() || !QDir().mkpath(m_dataDir)) {
        return false;
    }
    const QString path = m_dataDir + QStringLiteral("/credentials.dat");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(map).toJson(QJsonDocument::Compact));
    if (!file.commit()) {
        return false;
    }
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
    return true;
}

QByteArray CredentialStore::encrypt(const QByteArray &plain) const
{
    if (m_key.size() != 32) {
        return QByteArray();
    }
    QByteArray iv(16, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char *>(iv.data()), iv.size()) != 1) {
        return QByteArray();
    }

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        return QByteArray();
    }
    QByteArray cipher;
    cipher.resize(plain.size() + EVP_MAX_BLOCK_LENGTH);
    int outLen = 0;
    int total = 0;
    bool ok = EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), nullptr,
                                 reinterpret_cast<const unsigned char *>(m_key.constData()),
                                 reinterpret_cast<const unsigned char *>(iv.constData())) == 1;
    if (ok) {
        ok = EVP_EncryptUpdate(ctx, reinterpret_cast<unsigned char *>(cipher.data()), &outLen,
                               reinterpret_cast<const unsigned char *>(plain.constData()),
                               plain.size()) == 1;
        total = outLen;
    }
    if (ok) {
        ok = EVP_EncryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(cipher.data()) + total,
                                 &outLen) == 1;
        total += outLen;
    }
    EVP_CIPHER_CTX_free(ctx);
    if (!ok) {
        return QByteArray();
    }
    cipher.truncate(total);
    return iv + cipher;
}

QByteArray CredentialStore::decrypt(const QByteArray &cipher) const
{
    if (m_key.size() != 32 || cipher.size() < 16) {
        return QByteArray();
    }
    const QByteArray iv = cipher.left(16);
    const QByteArray body = cipher.mid(16);

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        return QByteArray();
    }
    QByteArray plain;
    plain.resize(body.size() + EVP_MAX_BLOCK_LENGTH);
    int outLen = 0;
    int total = 0;
    bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), nullptr,
                                 reinterpret_cast<const unsigned char *>(m_key.constData()),
                                 reinterpret_cast<const unsigned char *>(iv.constData())) == 1;
    if (ok) {
        ok = EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char *>(plain.data()), &outLen,
                               reinterpret_cast<const unsigned char *>(body.constData()),
                               body.size()) == 1;
        total = outLen;
    }
    if (ok) {
        ok = EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(plain.data()) + total,
                                 &outLen) == 1;
        total += outLen;
    }
    EVP_CIPHER_CTX_free(ctx);
    if (!ok) {
        return QByteArray();
    }
    plain.truncate(total);
    return plain;
}

bool CredentialStore::setPassword(const QString &host, const QString &username,
                                  const QString &password, QString *error)
{
    QMutexLocker locker(&m_mutex);
    if (m_key.size() != 32) {
        if (error) {
            *error = QStringLiteral("无法初始化凭据加密密钥");
        }
        return false;
    }
    const QByteArray encrypted = encrypt(password.toUtf8());
    if (encrypted.isEmpty()) {
        if (error) {
            *error = QStringLiteral("凭据加密失败");
        }
        return false;
    }
    QJsonObject map = readMap();
    map.insert(entryKey(host, username), QString::fromLatin1(encrypted.toBase64()));
    if (!writeMap(map)) {
        if (error) {
            *error = QStringLiteral("写入凭据文件失败");
        }
        return false;
    }
    return true;
}

QString CredentialStore::password(const QString &host, const QString &username) const
{
    QMutexLocker locker(&m_mutex);
    const QJsonObject map = readMap();
    const QJsonValue value = map.value(entryKey(host, username));
    if (!value.isString()) {
        return QString();
    }
    return QString::fromUtf8(decrypt(QByteArray::fromBase64(value.toString().toLatin1())));
}

bool CredentialStore::removePassword(const QString &host, const QString &username)
{
    QMutexLocker locker(&m_mutex);
    QJsonObject map = readMap();
    if (!map.contains(entryKey(host, username))) {
        return true;
    }
    map.remove(entryKey(host, username));
    return writeMap(map);
}

} // namespace services
} // namespace miaolan
