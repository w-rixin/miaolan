#include "services/search/SearchFilter.h"

#include <QChar>
#include <QRegularExpression>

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
    // 空分类或未知分类都不参与类型过滤（未知值按“全部类型”处理，含目录）。
    if (category.isEmpty() || !domain::isValidTypeCategory(category)) {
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


bool matchesFilterValues(const QString &extLower, bool isDir, qint64 size, qint64 mtime,
                         const QString &absPath, const domain::FilterSpec &filter,
                         domain::SourceType sourceType)
{
    if (filter.filterExtension && !filter.extension.isEmpty()) {
        QString wanted = normalizeQuery(filter.extension);
        if (wanted.startsWith(QLatin1Char('.'))) {
            wanted.remove(0, 1);
        }
        if (extLower != wanted) {
            return false;
        }
    }
    if (filter.filterSourceType && sourceType != filter.sourceType) {
        return false;
    }
    if (filter.onlyFolders && !isDir) {
        return false;
    }
    if (!matchesSearchCategory(extLower, isDir, filter.typeCategory)) {
        return false;
    }
    if (!filter.pathPrefix.isEmpty()) {
        const QString &prefix = filter.pathPrefix;
        if (prefix == QStringLiteral("/")) {
            // 根目录作为范围时匹配所有绝对路径。
            if (!absPath.startsWith(QLatin1Char('/'))) {
                return false;
            }
        } else if (absPath != prefix && !absPath.startsWith(prefix + QLatin1Char('/'))) {
            return false;
        }
    }
    if (filter.minSize >= 0 && size < filter.minSize) {
        return false;
    }
    if (filter.maxSize >= 0 && size > filter.maxSize) {
        return false;
    }
    if (filter.minMtime >= 0 && mtime < filter.minMtime) {
        return false;
    }
    if (filter.maxMtime >= 0 && mtime > filter.maxMtime) {
        return false;
    }
    return true;
}

bool validateNamePattern(const QString &pattern, bool regexMode, QString *error)
{
    if (pattern.isEmpty() || !regexMode) {
        return true;
    }
    const QRegularExpression expression(pattern);
    if (!expression.isValid()) {
        if (error) {
            *error = QStringLiteral("正则表达式无效：%1").arg(expression.errorString());
        }
        return false;
    }
    return true;
}

bool matchesNamePattern(const QString &name, const QString &pattern, bool regexMode,
                        bool caseSensitive, QString *error)
{
    if (pattern.isEmpty()) {
        return true;
    }
    const Qt::CaseSensitivity sensitivity = caseSensitive ? Qt::CaseSensitive
                                                          : Qt::CaseInsensitive;
    if (regexMode) {
        QRegularExpression expression(pattern);
        if (!expression.isValid()) {
            if (error) {
                *error = QStringLiteral("正则表达式无效：%1").arg(expression.errorString());
            }
            return false;
        }
        expression.setPatternOptions(caseSensitive ? QRegularExpression::NoPatternOption
                                                   : QRegularExpression::CaseInsensitiveOption);
        return expression.match(name).hasMatch();
    }
    if (pattern.contains(QLatin1Char('*')) || pattern.contains(QLatin1Char('?'))) {
        QRegularExpression expression(
            QRegularExpression::wildcardToRegularExpression(pattern),
            caseSensitive ? QRegularExpression::NoPatternOption
                          : QRegularExpression::CaseInsensitiveOption);
        return expression.match(name).hasMatch();
    }
    return name.contains(pattern, sensitivity);
}

} // namespace services
} // namespace miaolan
