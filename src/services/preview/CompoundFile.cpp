#include "services/preview/CompoundFile.h"

#include <QtGlobal>

namespace miaolan {
namespace services {
namespace {

constexpr quint32 kEndOfChain = 0xFFFFFFFEu;
constexpr quint32 kFreeSect = 0xFFFFFFFFu;
constexpr quint32 kFatSect = 0xFFFFFFFDu;
constexpr int kHeaderSize = 512;
constexpr int kDirEntrySize = 128;

quint16 readU16(const QByteArray &data, int offset)
{
    if (offset < 0 || offset + 2 > data.size()) {
        return 0;
    }
    return static_cast<quint16>(static_cast<quint8>(data.at(offset))
                                | (static_cast<quint16>(static_cast<quint8>(data.at(offset + 1)))
                                   << 8));
}

quint32 readU32(const QByteArray &data, int offset)
{
    if (offset < 0 || offset + 4 > data.size()) {
        return 0;
    }
    quint32 value = 0;
    for (int index = 3; index >= 0; --index) {
        value = (value << 8) | static_cast<quint8>(data.at(offset + index));
    }
    return value;
}

quint64 readU64(const QByteArray &data, int offset)
{
    const quint64 low = readU32(data, offset);
    const quint64 high = readU32(data, offset + 4);
    return low | (high << 32);
}

bool isSectorId(quint32 id)
{
    return id < 0xFFFFFFF0u;
}

} // namespace

bool CompoundFile::open(const QByteArray &data, QString *error)
{
    m_data = data;
    m_fat.clear();
    m_miniFat.clear();
    m_entries.clear();
    m_miniStream.clear();
    if (data.size() < kHeaderSize) {
        *error = QStringLiteral("文件过小，不是复合文档");
        return false;
    }
    static const unsigned char kMagic[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1};
    for (int index = 0; index < 8; ++index) {
        if (static_cast<quint8>(data.at(index)) != kMagic[index]) {
            *error = QStringLiteral("不是 OLE2 复合文档");
            return false;
        }
    }
    const int sectorShift = readU16(data, 0x1E);
    const int miniShift = readU16(data, 0x20);
    if (sectorShift < 9 || sectorShift > 12 || miniShift != 6) {
        *error = QStringLiteral("复合文档扇区参数异常");
        return false;
    }
    m_sectorSize = 1 << sectorShift;
    m_miniSectorSize = 1 << miniShift;
    m_miniCutoff = readU32(data, 0x38);
    const quint32 numFatSectors = readU32(data, 0x2C);
    const quint32 firstDirSector = readU32(data, 0x30);
    const quint32 firstMiniFat = readU32(data, 0x3C);
    const quint32 numMiniFatSectors = readU32(data, 0x40);
    const quint32 firstDifat = readU32(data, 0x44);
    const quint32 numDifatSectors = readU32(data, 0x48);

    // 收集 FAT 扇区编号：头部内嵌 109 项 + DIFAT 扇区链。
    QList<quint32> fatSectorIds;
    for (int index = 0; index < 109 && fatSectorIds.size() < static_cast<int>(numFatSectors);
         ++index) {
        const quint32 id = readU32(data, 0x4C + index * 4);
        if (isSectorId(id)) {
            fatSectorIds.append(id);
        }
    }
    quint32 difatSector = firstDifat;
    const int entriesPerSector = m_sectorSize / 4;
    for (quint32 step = 0; step < numDifatSectors && isSectorId(difatSector) && step < 4096;
         ++step) {
        const QByteArray block = sector(difatSector);
        if (block.size() < m_sectorSize) {
            break;
        }
        for (int index = 0; index < entriesPerSector - 1; ++index) {
            const quint32 id = readU32(block, index * 4);
            if (isSectorId(id)) {
                fatSectorIds.append(id);
            }
        }
        difatSector = readU32(block, (entriesPerSector - 1) * 4);
    }
    if (fatSectorIds.isEmpty()) {
        *error = QStringLiteral("复合文档缺少 FAT");
        return false;
    }

    for (const quint32 fatId : fatSectorIds) {
        const QByteArray block = sector(fatId);
        if (block.size() < m_sectorSize) {
            continue;
        }
        for (int index = 0; index < entriesPerSector; ++index) {
            m_fat.append(readU32(block, index * 4));
        }
    }

    // 读取目录流。
    QByteArray directory;
    quint32 current = firstDirSector;
    const int maxSectors = data.size() / m_sectorSize + 2;
    for (int step = 0; step < maxSectors && isSectorId(current); ++step) {
        if (static_cast<int>(current) >= m_fat.size()) {
            break;
        }
        const QByteArray block = sector(current);
        if (block.size() < m_sectorSize) {
            break;
        }
        directory.append(block);
        current = m_fat.at(static_cast<int>(current));
    }
    if (directory.isEmpty()) {
        *error = QStringLiteral("复合文档缺少目录");
        return false;
    }

    const bool version3 = readU16(data, 0x1A) == 3;
    DirEntry root;
    for (int offset = 0; offset + kDirEntrySize <= directory.size(); offset += kDirEntrySize) {
        const int nameBytes = qBound(0, static_cast<int>(readU16(directory, offset + 0x40)), 64);
        QString name;
        for (int index = 0; index + 1 < nameBytes; index += 2) {
            const ushort code = readU16(directory, offset + index);
            if (code == 0) {
                break;
            }
            name.append(QChar(code));
        }
        DirEntry entry;
        entry.name = name;
        entry.type = static_cast<quint8>(directory.at(offset + 0x42));
        entry.startSector = readU32(directory, offset + 0x74);
        entry.size = version3 ? static_cast<quint64>(readU32(directory, offset + 0x78))
                              : readU64(directory, offset + 0x78);
        if (entry.type == 5) {
            root = entry;
        } else if (entry.type == 2 && !entry.name.isEmpty()) {
            m_entries.append(entry);
        }
    }

    if (isSectorId(firstMiniFat) && numMiniFatSectors > 0) {
        quint32 miniFatSector = firstMiniFat;
        for (quint32 step = 0; step < numMiniFatSectors && isSectorId(miniFatSector)
                                                         && step < 4096;
             ++step) {
            if (static_cast<int>(miniFatSector) >= m_fat.size()) {
                break;
            }
            const QByteArray block = sector(miniFatSector);
            if (block.size() < m_sectorSize) {
                break;
            }
            for (int index = 0; index < entriesPerSector; ++index) {
                m_miniFat.append(readU32(block, index * 4));
            }
            miniFatSector = m_fat.at(static_cast<int>(miniFatSector));
        }
        if (root.size > 0 && isSectorId(root.startSector)) {
            m_miniStream = readRegular(root.startSector, root.size);
        }
    }
    return true;
}

QByteArray CompoundFile::sector(quint32 id) const
{
    const qint64 offset = (static_cast<qint64>(id) + 1) * m_sectorSize;
    if (id >= 0xFFFFFFF0u || offset < 0 || offset + m_sectorSize > m_data.size()) {
        return QByteArray();
    }
    return m_data.mid(static_cast<int>(offset), m_sectorSize);
}

QByteArray CompoundFile::readRegular(quint32 start, quint64 size) const
{
    QByteArray out;
    quint32 current = start;
    const int maxSteps = m_fat.size() + 1;
    for (int step = 0; step < maxSteps && isSectorId(current); ++step) {
        if (static_cast<int>(current) >= m_fat.size()) {
            break;
        }
        const QByteArray block = sector(current);
        if (block.size() < m_sectorSize) {
            break;
        }
        out.append(block);
        if (static_cast<quint64>(out.size()) >= size) {
            break;
        }
        current = m_fat.at(static_cast<int>(current));
    }
    if (size > 0 && static_cast<quint64>(out.size()) > size) {
        out.truncate(static_cast<int>(size));
    }
    return out;
}

QByteArray CompoundFile::readMini(quint32 start, quint64 size) const
{
    QByteArray out;
    quint32 current = start;
    const int maxSteps = m_miniFat.size() + 1;
    for (int step = 0; step < maxSteps && isSectorId(current); ++step) {
        if (static_cast<int>(current) >= m_miniFat.size()) {
            break;
        }
        const qint64 offset = static_cast<qint64>(current) * m_miniSectorSize;
        if (offset < 0 || offset + m_miniSectorSize > m_miniStream.size()) {
            break;
        }
        out.append(m_miniStream.mid(static_cast<int>(offset), m_miniSectorSize));
        if (static_cast<quint64>(out.size()) >= size) {
            break;
        }
        current = m_miniFat.at(static_cast<int>(current));
    }
    if (size > 0 && static_cast<quint64>(out.size()) > size) {
        out.truncate(static_cast<int>(size));
    }
    return out;
}

bool CompoundFile::hasStream(const QString &name) const
{
    for (const DirEntry &entry : m_entries) {
        if (entry.name.compare(name, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

QByteArray CompoundFile::stream(const QString &name) const
{
    for (const DirEntry &entry : m_entries) {
        if (entry.name.compare(name, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (entry.size == 0) {
            return QByteArray();
        }
        if (entry.size < m_miniCutoff) {
            return readMini(entry.startSector, entry.size);
        }
        return readRegular(entry.startSector, entry.size);
    }
    return QByteArray();
}

} // namespace services
} // namespace miaolan
