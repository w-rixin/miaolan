#include "infra/Checksum.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QRegularExpression>

namespace miaolan {
namespace infra {
namespace {

constexpr qint64 kChunkSize = 1024 * 1024;

QString hashToString(const QByteArray &digest)
{
    return QString::fromLatin1(digest.toHex());
}

bool readFileHash(const QString &path, QCryptographicHash::Algorithm algorithm, QByteArray *out,
                  QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QObject::tr("无法读取文件：%1").arg(file.errorString());
        }
        return false;
    }
    QCryptographicHash hash(algorithm);
    while (!file.atEnd()) {
        const QByteArray chunk = file.read(kChunkSize);
        if (chunk.isEmpty()) {
            break;
        }
        hash.addData(chunk);
    }
    file.close();
    *out = hash.result();
    return true;
}

// 从一行 "abcdef  filename" 或纯 hex 中提取摘要。
QString firstHexInLine(const QString &line)
{
    static const QRegularExpression hex(QStringLiteral("\\b[0-9a-fA-F]{32,64}\\b"));
    const QRegularExpressionMatch match = hex.match(line);
    return match.hasMatch() ? match.captured().toLower() : QString();
}

} // namespace

bool computeChecksums(const QString &path, ChecksumValues *out, QString *error)
{
    if (out) {
        *out = ChecksumValues();
    }
    QByteArray md5;
    if (!readFileHash(path, QCryptographicHash::Md5, &md5, error)) {
        return false;
    }
    QByteArray sha1;
    if (!readFileHash(path, QCryptographicHash::Sha1, &sha1, error)) {
        return false;
    }
    QByteArray sha256;
    if (!readFileHash(path, QCryptographicHash::Sha256, &sha256, error)) {
        return false;
    }
    if (out) {
        out->md5 = hashToString(md5);
        out->sha1 = hashToString(sha1);
        out->sha256 = hashToString(sha256);
    }
    return true;
}

QString checksumHex(const QString &path, ChecksumKind kind, QString *error)
{
    QCryptographicHash::Algorithm algorithm = QCryptographicHash::Sha256;
    switch (kind) {
    case ChecksumKind::Md5:
        algorithm = QCryptographicHash::Md5;
        break;
    case ChecksumKind::Sha1:
        algorithm = QCryptographicHash::Sha1;
        break;
    case ChecksumKind::Sha256:
        break;
    }
    QByteArray digest;
    if (!readFileHash(path, algorithm, &digest, error)) {
        return QString();
    }
    return hashToString(digest);
}

QVector<SidecarCheck> checkSidecars(const QString &filePath, const ChecksumValues &values)
{
    QVector<SidecarCheck> result;
    const QFileInfo info(filePath);
    const QString base = info.absolutePath() + QStringLiteral("/") + info.completeBaseName();
    struct Candidate {
        const char *suffix;
        ChecksumKind kind;
        const QString *expected;
    };
    const Candidate candidates[] = {
        {".md5", ChecksumKind::Md5, &values.md5},
        {".sha1", ChecksumKind::Sha1, &values.sha1},
        {".sha256", ChecksumKind::Sha256, &values.sha256},
        {".md5sum", ChecksumKind::Md5, &values.md5},
        {".sha1sum", ChecksumKind::Sha1, &values.sha1},
        {".sha256sum", ChecksumKind::Sha256, &values.sha256},
    };
    for (const Candidate &candidate : candidates) {
        if (candidate.expected->isEmpty()) {
            continue;
        }
        const QString sidecar = base + QString::fromLatin1(candidate.suffix);
        QFile file(sidecar);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }
        const QString first = QString::fromUtf8(file.readLine()).trimmed();
        file.close();
        const QString hex = firstHexInLine(first);
        if (hex.isEmpty()) {
            continue;
        }
        SidecarCheck check;
        check.file = sidecar;
        check.kind = candidate.kind;
        check.matched = hex == *candidate.expected;
        result.append(check);
    }
    return result;
}

} // namespace infra
} // namespace miaolan
