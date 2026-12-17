#include "services/lan/LanTransferSession.h"

#include "services/lan/LanPathList.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariant>
#include <QtGlobal>

namespace miaolan {
namespace services {
namespace lan {
namespace {

constexpr qint64 kChunkSize = 64 * 1024;

QString metaKey(const QString &relPath, qint64 size)
{
    return lanResumeKey(relPath, size);
}

bool readMeta(const QString &path, QString *key, qint64 *offset)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!document.isObject()) {
        return false;
    }
    const QJsonObject object = document.object();
    *key = object.value(QStringLiteral("key")).toString();
    *offset = object.value(QStringLiteral("off")).toVariant().toLongLong();
    return *offset >= 0;
}

// 扫描基址与改名候选，找回逻辑键匹配且偏移与 .part 大小对齐的续传点。
bool findResumableTarget(const QString &inbox, const QString &relPath, qint64 total,
                         const QString &expectedKey, QString *targetOut, qint64 *offsetOut)
{
    const QStringList candidates = lanInboxCandidates(inbox, relPath);
    for (const QString &candidate : candidates) {
        QString cachedKey;
        qint64 cachedOffset = 0;
        if (!readMeta(candidate + QStringLiteral(".meta"), &cachedKey, &cachedOffset)) {
            continue;
        }
        if (cachedKey != expectedKey || cachedOffset <= 0 || cachedOffset >= total ||
            cachedOffset % kChunkSize != 0) {
            continue;
        }
        const QString partPath = candidate + QStringLiteral(".part");
        if (!QFileInfo::exists(partPath) || QFileInfo(partPath).size() != cachedOffset) {
            continue;
        }
        *targetOut = candidate;
        *offsetOut = cachedOffset;
        return true;
    }
    return false;
}

} // namespace

void LanTransferSession::handleOffer(const LanFrame &frame)
{
    if (m_role != Role::Receiver || m_offerReceived) {
        return;
    }
    m_offerReceived = true;
    m_fileName = frame.header.value(QStringLiteral("n")).toString();
    m_totalBytes = frame.header.value(QStringLiteral("s")).toVariant().toLongLong();
    m_relPath = frame.header.value(QStringLiteral("p")).toString();
    m_peerName = frame.header.value(QStringLiteral("fn")).toString();
    if (m_totalBytes < 0) {
        fail(QStringLiteral("收到非法文件大小"));
        return;
    }
    // 安全闸门：拒绝目录穿越/绝对路径/盘符/NUL 的恶意 relPath，不静默改写。
    if (isUnsafeLanRelPath(m_relPath)) {
        const QString reason = QStringLiteral("拒绝不安全的相对路径：%1").arg(m_relPath);
        writeFrame(ackHeader(false, reason), QByteArray());
        fail(reason);
        return;
    }
    m_state = domain::LanTransferState::Transferring;
    prepareReceiverTarget(nullptr);
    if (!m_file) {
        return;
    }
    if (m_resumeOffset > 0) {
        emit progress(m_taskId, m_resumeOffset, m_totalBytes);
    }
}

void LanTransferSession::prepareReceiverTarget(qint64 *resumeOut)
{
    const QString inbox = m_inboxDir.isEmpty() ? QDir::homePath() : m_inboxDir;
    QDir().mkpath(inbox);

    // 扫描基址与改名候选，找回上次中断留下的 .part（同一 relPath + size 视为同一逻辑文件）。
    const QString expectedKey = metaKey(m_relPath, m_totalBytes);
    QString resumedTarget;
    qint64 resumedOffset = 0;
    const bool resume = findResumableTarget(inbox, m_relPath, m_totalBytes, expectedKey,
                                            &resumedTarget, &resumedOffset);
    if (resume) {
        m_filePath = resumedTarget;
        m_resumeOffset = resumedOffset;
    } else {
        m_filePath = uniqueInboxPath(inbox, m_relPath);
        m_resumeOffset = 0;
    }
    m_partPath = m_filePath + QStringLiteral(".part");
    m_metaPath = m_filePath + QStringLiteral(".meta");

    // 安全闸门：校验最终目标确在接收箱内，且路径链上无符号链接（防逃逸）。
    if (!isLanPathInsideInbox(inbox, m_filePath)) {
        const QString reason = QStringLiteral("目标路径越出接收箱或含符号链接，已拒绝");
        writeFrame(ackHeader(false, reason), QByteArray());
        fail(reason);
        return;
    }

    // relPath 可能含子目录（目录 flatten 传输），落盘前须先建齐父目录。
    const QString parentDir = QFileInfo(m_filePath).absolutePath();
    if (!QDir().mkpath(parentDir)) {
        fail(QStringLiteral("无法创建接收目录：%1").arg(parentDir));
        return;
    }

    m_file = new QFile(m_partPath, this);
    const QIODevice::OpenMode mode = resume ? (QIODevice::WriteOnly | QIODevice::Append)
                                            : (QIODevice::WriteOnly | QIODevice::Truncate);
    if (!m_file->open(mode)) {
        fail(QStringLiteral("无法创建接收文件：%1").arg(m_filePath));
        return;
    }
    if (resume) {
        m_chunkIndex = static_cast<int>(m_resumeOffset / kChunkSize);
        m_doneBytes = m_resumeOffset;
    }
    writeResumeMeta(m_resumeOffset);
    // 同意并开始接收；Ack 携带当前偏移，发送端据此续发。
    writeFrame(ackResumeHeader(m_resumeOffset), QByteArray());
    if (resumeOut) {
        *resumeOut = m_resumeOffset;
    }
}

void LanTransferSession::writeResumeMeta(qint64 offset)
{
    if (m_metaPath.isEmpty()) {
        return;
    }
    QJsonObject object;
    object.insert(QStringLiteral("key"), metaKey(m_relPath, m_totalBytes));
    object.insert(QStringLiteral("off"), offset);
    QFile file(m_metaPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
        file.close();
    }
}

void LanTransferSession::handleData(const LanFrame &frame)
{
    if (m_role != Role::Receiver || !m_file || !m_file->isOpen()) {
        return;
    }
    const int seq = frame.header.value(QStringLiteral("seq")).toInt(-1);
    const quint32 crc = static_cast<quint32>(
        frame.header.value(QStringLiteral("crc")).toVariant().toULongLong());
    if (seq != m_chunkIndex) {
        fail(QStringLiteral("数据块序号不连续（期望 %1，实际 %2）").arg(m_chunkIndex).arg(seq));
        return;
    }
    if (crc32(frame.payload) != crc) {
        fail(QStringLiteral("数据块 %1 校验失败").arg(seq));
        return;
    }
    if (m_file->write(frame.payload) != frame.payload.size()) {
        fail(QStringLiteral("写入接收文件失败"));
        return;
    }
    m_file->flush();
    m_doneBytes += frame.payload.size();
    ++m_chunkIndex;
    emit progress(m_taskId, m_doneBytes, m_totalBytes);
    // 每个完整块落盘后立即记录偏移，连接中断后可从此处续传。
    writeResumeMeta(m_doneBytes);
    writeFrame(ackHeader(seq), QByteArray());
}

void LanTransferSession::handleDone()
{
    if (m_role != Role::Receiver || !m_file) {
        return;
    }
    m_file->flush();
    m_file->close();
    const QString temp = m_partPath;
    if (QFile::exists(m_filePath) && !QFile::remove(m_filePath)) {
        fail(QStringLiteral("无法覆盖已存在的文件"));
        return;
    }
    if (!QFile::rename(temp, m_filePath)) {
        fail(QStringLiteral("无法提交接收文件"));
        return;
    }
    QFile::remove(m_metaPath);
    writeFrame(ackHeader(-2), QByteArray());
    finishOk(m_filePath);
}

} // namespace lan
} // namespace services
} // namespace miaolan
