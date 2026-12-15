#include "services/search/SearchFilter.h"

#include <QChar>

namespace miaolan {
namespace services {
namespace {

bool inList(const QString &value, const QStringList &candidates)
{
    for (const QString &candidate : candidates) {
        if (value == candidate) {
            return true;
        }
    }
    return false;
}

} // namespace

QString normalizeQuery(const QString &text)
{
    return text.trimmed().toLower();
}

QStringList splitSearchNeedles(const QString &text)
{
    QStringList tokens;
    QString current;
    bool inQuote = false;
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch == QLatin1Char('"') || ch == QChar(0x201C) || ch == QChar(0x201D)) {
            inQuote = !inQuote;
            continue;
        }
        if (ch.isSpace() && !inQuote) {
            if (!current.isEmpty()) {
                tokens.append(current);
                current.clear();
            }
        } else {
            current.append(ch);
        }
    }
    if (!current.isEmpty()) {
        tokens.append(current);
    }
    return tokens;
}

QString lowerExtensionOf(const QString &name)
{
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot == name.size() - 1) {
        return QString();
    }
    return name.mid(dot + 1).toLower();
}

bool matchesSearchCategory(const QString &extLower, bool isDir, const QString &category)
{
    if (category.isEmpty()) {
        return true;
    }
    if (category == QStringLiteral("folders")) {
        return isDir;
    }
    if (isDir) {
        return false;
    }

    static const QStringList documents = {
        QStringLiteral("doc"), QStringLiteral("docx"), QStringLiteral("pdf"),
        QStringLiteral("txt"), QStringLiteral("md"),   QStringLiteral("rtf"),
        QStringLiteral("odt"), QStringLiteral("wps")
    };
    static const QStringList sheets = {
        QStringLiteral("xls"), QStringLiteral("xlsx"), QStringLiteral("csv"),
        QStringLiteral("et"),  QStringLiteral("ods")
    };
    static const QStringList slides = {
        QStringLiteral("ppt"), QStringLiteral("pptx"), QStringLiteral("dps"),
        QStringLiteral("odp")
    };
    static const QStringList images = {
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"),
        QStringLiteral("gif"), QStringLiteral("bmp"),  QStringLiteral("webp"),
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("ico"),
        QStringLiteral("svg")
    };
    static const QStringList media = {
        QStringLiteral("mp3"), QStringLiteral("mp4"), QStringLiteral("avi"),
        QStringLiteral("mov"), QStringLiteral("wmv"), QStringLiteral("flv"),
        QStringLiteral("mkv"), QStringLiteral("wma"), QStringLiteral("wav"),
        QStringLiteral("aac"), QStringLiteral("m4a")
    };
    static const QStringList archives = {
        QStringLiteral("zip"), QStringLiteral("rar"), QStringLiteral("7z"),
        QStringLiteral("tar"), QStringLiteral("gz"),  QStringLiteral("bz2"),
        QStringLiteral("jar"), QStringLiteral("apk")
    };

    if (category == QStringLiteral("documents")) {
        return inList(extLower, documents);
    }
    if (category == QStringLiteral("sheets")) {
        return inList(extLower, sheets);
    }
    if (category == QStringLiteral("slides")) {
        return inList(extLower, slides);
    }
    if (category == QStringLiteral("images")) {
        return inList(extLower, images);
    }
    if (category == QStringLiteral("media")) {
        return inList(extLower, media);
    }
    if (category == QStringLiteral("archives")) {
        return inList(extLower, archives);
    }
    if (category == QStringLiteral("others")) {
        return !inList(extLower, documents) && !inList(extLower, sheets)
               && !inList(extLower, slides) && !inList(extLower, images)
               && !inList(extLower, media) && !inList(extLower, archives);
    }
    return true;
}

} // namespace services
} // namespace miaolan
