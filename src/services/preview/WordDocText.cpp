#include "services/preview/WordDocText.h"

#include "services/preview/CompoundFile.h"

#include <QList>
#include <QVector>

namespace miaolan {
namespace services {
namespace {

constexpr int kFibMinSize = 0x1AA;
constexpr int kFibCcpText = 0x4C;
constexpr int kFibFcClx = 0x1A2;
constexpr int kFibLcbClx = 0x1A6;
constexpr qint64 kMaxDocBytes = 64 * 1024 * 1024;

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

// cp1252 中 0x80–0x9F 区间与 Unicode 的映射（压缩文本为单字节 ANSI）。
ushort cp1252Code(quint8 byte)
{
    static const ushort table[32] = {
        0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
        0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD, 0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
        0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178};
    if (byte >= 0x80 && byte <= 0x9F) {
        return table[byte - 0x80];
    }
    return byte;
}

// 按 MS-DOC 约定过滤域代码（0x13 指令开始 / 0x14 结果开始 / 0x15 结束），并把控制符转为换行等。
void appendCleanWordText(const QString &raw, QString *out)
{
    QVector<bool> stack;
    for (int index = 0; index < raw.size(); ++index) {
        const ushort code = raw.at(index).unicode();
        if (code == 0x13) {
            stack.append(true);
            continue;
        }
        if (code == 0x14) {
            if (!stack.isEmpty()) {
                stack.last() = false;
            }
            continue;
        }
        if (code == 0x15) {
            if (!stack.isEmpty()) {
                stack.removeLast();
            }
            continue;
        }
        bool hidden = false;
        for (int level = 0; level < stack.size(); ++level) {
            if (stack.at(level)) {
                hidden = true;
                break;
            }
        }
        if (hidden) {
            continue;
        }
        switch (code) {
        case 0x0D:
        case 0x0B:
        case 0x0C:
            out->append(QLatin1Char('\n'));
            break;
        case 0x07:
            out->append(QLatin1Char('\t'));
            break;
        case 0x09:
            out->append(QLatin1Char('\t'));
            break;
        case 0x1E:
            out->append(QLatin1Char('-'));
            break;
        default:
            if (code >= 0x20 && code != 0x7F) {
                out->append(QChar(code));
            }
            break;
        }
    }
}

bool parsePlcPcd(const QByteArray &plc, const QByteArray &wordDocument, int ccpText,
                 QString *text, QString *error)
{
    const int count = (plc.size() - 4) / 12;
    if (plc.size() < 16 || count <= 0) {
        *error = QStringLiteral("文本分片表为空");
        return false;
    }
    const int pcdBase = (count + 1) * 4;
    QString raw;
    for (int index = 0; index < count; ++index) {
        const int cpStart = static_cast<int>(readU32(plc, index * 4));
        const int cpEnd = static_cast<int>(readU32(plc, (index + 1) * 4));
        if (cpEnd <= cpStart) {
            continue;
        }
        int chars = cpEnd - cpStart;
        if (ccpText > 0) {
            if (cpStart >= ccpText) {
                continue;
            }
            chars = qMin(chars, ccpText - cpStart);
        }
        const quint32 fcRaw = readU32(plc, pcdBase + index * 8 + 2);
        const bool compressed = (fcRaw & 0x40000000u) != 0;
        int fc = static_cast<int>(fcRaw & 0x3FFFFFFFu);
        if (compressed) {
            fc /= 2;
        }
        if (compressed) {
            if (fc + chars > wordDocument.size()) {
                chars = wordDocument.size() - fc;
            }
            for (int offset = 0; offset < chars; ++offset) {
                raw.append(QChar(cp1252Code(static_cast<quint8>(wordDocument.at(fc + offset)))));
            }
        } else {
            if (fc + chars * 2 > wordDocument.size()) {
                chars = (wordDocument.size() - fc) / 2;
            }
            for (int offset = 0; offset < chars; ++offset) {
                raw.append(QChar(readU16(wordDocument, fc + offset * 2)));
            }
        }
    }
    appendCleanWordText(raw, text);
    return true;
}

} // namespace

bool extractLegacyDocText(const QByteArray &fileData, QString *text, QString *error)
{
    text->clear();
    if (fileData.size() < 512) {
        *error = QStringLiteral("文件过小");
        return false;
    }
    if (fileData.size() > kMaxDocBytes) {
        *error = QStringLiteral("文档超过 64 MB，暂不内置预览");
        return false;
    }
    CompoundFile file;
    if (!file.open(fileData, error)) {
        return false;
    }
    const QByteArray wordDocument = file.stream(QStringLiteral("WordDocument"));
    if (wordDocument.size() < kFibMinSize) {
        *error = QStringLiteral("缺少 WordDocument 流");
        return false;
    }
    if (readU16(wordDocument, 0) != 0xA5EC) {
        *error = QStringLiteral("不是 Word 97-2003 文档格式");
        return false;
    }
    const quint16 flags = readU16(wordDocument, 0x0A);
    const QString tableName = (flags & 0x0200) ? QStringLiteral("1Table")
                                               : QStringLiteral("0Table");
    const QByteArray table = file.stream(tableName);
    const quint32 fcClx = readU32(wordDocument, kFibFcClx);
    const quint32 lcbClx = readU32(wordDocument, kFibLcbClx);
    if (table.isEmpty() || lcbClx == 0 || static_cast<qint64>(fcClx) + lcbClx > table.size()) {
        *error = QStringLiteral("文档结构表缺失");
        return false;
    }
    const int ccpText = static_cast<int>(readU32(wordDocument, kFibCcpText));
    const int clxStart = static_cast<int>(fcClx);
    const int clxEnd = clxStart + static_cast<int>(lcbClx);
    int pos = clxStart;
    while (pos + 5 <= clxEnd) {
        const quint8 clxt = static_cast<quint8>(table.at(pos));
        if (clxt == 0x01) {
            const quint16 cb = readU16(table, pos + 1);
            pos += 3 + cb;
            continue;
        }
        if (clxt == 0x02) {
            const quint32 lcb = readU32(table, pos + 1);
            if (static_cast<quint64>(pos) + 5 + lcb > static_cast<quint64>(clxEnd)) {
                *error = QStringLiteral("文本分片表越界");
                return false;
            }
            if (!parsePlcPcd(table.mid(pos + 5, static_cast<int>(lcb)), wordDocument, ccpText,
                             text, error)) {
                return false;
            }
            if (text->trimmed().isEmpty()) {
                *error = QStringLiteral("未提取到正文文本");
                return false;
            }
            return true;
        }
        break;
    }
    *error = QStringLiteral("未找到文本分片表");
    return false;
}

} // namespace services
} // namespace miaolan
