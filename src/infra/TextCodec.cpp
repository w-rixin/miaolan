#include "infra/TextCodec.h"

#include <QTextCodec>

namespace miaolan {
namespace infra {

bool isValidUtf8(const QByteArray &bytes)
{
    const unsigned char *data = reinterpret_cast<const unsigned char *>(bytes.constData());
    const int size = bytes.size();
    int index = 0;
    while (index < size) {
        const unsigned char lead = data[index];
        if (lead < 0x80) {
            ++index;
            continue;
        }
        int extra = 0;
        unsigned int code = 0;
        if ((lead & 0xE0) == 0xC0) {
            extra = 1;
            code = lead & 0x1F;
        } else if ((lead & 0xF0) == 0xE0) {
            extra = 2;
            code = lead & 0x0F;
        } else if ((lead & 0xF8) == 0xF0) {
            extra = 3;
            code = lead & 0x07;
        } else {
            return false;
        }
        if (index + extra >= size) {
            return false;
        }
        for (int offset = 1; offset <= extra; ++offset) {
            const unsigned char next = data[index + offset];
            if ((next & 0xC0) != 0x80) {
                return false;
            }
            code = (code << 6) | (next & 0x3F);
        }
        if (extra == 1 && code < 0x80) {
            return false;
        }
        if (extra == 2 && code < 0x800) {
            return false;
        }
        if (extra == 3 && code < 0x10000) {
            return false;
        }
        if (code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
            return false;
        }
        index += extra + 1;
    }
    return true;
}

QString decodeLegacyName(const QByteArray &bytes)
{
    if (bytes.isEmpty()) {
        return QString();
    }
    if (isValidUtf8(bytes)) {
        return QString::fromUtf8(bytes);
    }
    QTextCodec *codec = QTextCodec::codecForName("GB18030");
    if (!codec) {
        codec = QTextCodec::codecForName("GBK");
    }
    if (codec) {
        return codec->toUnicode(bytes);
    }
    return QString::fromLocal8Bit(bytes);
}

QString decodeTextBytes(const QByteArray &data)
{
    static const QByteArray kUtf8Bom("\xEF\xBB\xBF");
    if (data.startsWith(kUtf8Bom)) {
        return QString::fromUtf8(data.constData() + 3, data.size() - 3);
    }
    if (data.size() >= 2) {
        const unsigned char first = static_cast<unsigned char>(data.at(0));
        const unsigned char second = static_cast<unsigned char>(data.at(1));
        if (first == 0xFF && second == 0xFE) {
            QTextCodec *codec = QTextCodec::codecForName("UTF-16LE");
            if (codec) {
                return codec->toUnicode(data.mid(2));
            }
        }
        if (first == 0xFE && second == 0xFF) {
            QTextCodec *codec = QTextCodec::codecForName("UTF-16BE");
            if (codec) {
                return codec->toUnicode(data.mid(2));
            }
        }
    }
    if (isValidUtf8(data)) {
        return QString::fromUtf8(data);
    }
    return decodeLegacyName(data);
}

} // namespace infra
} // namespace miaolan
