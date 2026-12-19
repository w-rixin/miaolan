#include "services/diff/TextDiff.h"

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QTextCodec>

namespace miaolan {
namespace services {

bool readTextLines(const QString &path, QStringList *lines, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("无法读取文件：%1").arg(file.errorString());
        }
        return false;
    }
    const QByteArray raw = file.readAll();
    if (raw.contains('\0')) {
        if (error) {
            *error = QStringLiteral("二进制文件不支持文本比较");
        }
        return false;
    }

    // 优先 UTF-8（含 BOM），失败回退 GB18030。
    QString text = QString::fromUtf8(raw);
    if (text.contains(QChar(0xFFFD))) {
        QTextCodec *gb18030 = QTextCodec::codecForName("GB18030");
        if (gb18030) {
            const QString candidate = gb18030->toUnicode(raw);
            if (!candidate.contains(QChar(0xFFFD))) {
                text = candidate;
            }
        }
    }
    if (text.startsWith(QChar(0xFEFF))) {
        text.remove(0, 1);
    }
    if (lines) {
        *lines = text.split('\n');
        for (QString &line : *lines) {
            if (line.endsWith(QChar('\r'))) {
                line.chop(1);
            }
        }
    }
    return true;
}

} // namespace services
} // namespace miaolan
