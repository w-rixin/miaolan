#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace miaolan {
namespace services {

// OLE2 复合文档（.doc/.xls/.ppt 等）只读解析器：打开文件字节后可按流名读取流内容。
class CompoundFile
{
public:
    bool open(const QByteArray &data, QString *error);
    bool hasStream(const QString &name) const;
    QByteArray stream(const QString &name) const;

private:
    struct DirEntry {
        QString name;
        int type = 0;
        quint32 startSector = 0xFFFFFFFEu;
        quint64 size = 0;
    };
    QByteArray sector(quint32 id) const;
    QByteArray readRegular(quint32 start, quint64 size) const;
    QByteArray readMini(quint32 start, quint64 size) const;

    QByteArray m_data;
    int m_sectorSize = 512;
    int m_miniSectorSize = 64;
    quint32 m_miniCutoff = 4096;
    QList<quint32> m_fat;
    QList<quint32> m_miniFat;
    QList<DirEntry> m_entries;
    QByteArray m_miniStream;
};

} // namespace services
} // namespace miaolan
