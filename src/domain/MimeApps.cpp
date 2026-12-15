#include "domain/MimeApps.h"

#include <QChar>
#include <QStringList>

namespace miaolan {
namespace domain {
namespace {

const char kDirectoryKey[] = "inode/directory=";

bool isSectionHeader(const QString &line)
{
    const QString trimmed = line.trimmed();
    return trimmed.startsWith(QLatin1Char('[')) && trimmed.endsWith(QLatin1Char(']'));
}

bool isDefaultSectionHeader(const QString &line)
{
    return line.trimmed() == QStringLiteral("[Default Applications]");
}

bool isDirectoryLine(const QString &line)
{
    return line.trimmed().startsWith(QString::fromLatin1(kDirectoryKey));
}

// 找到首个 [Default Applications] 段；begin 指向段头下一行，end 指向下一个段头或末尾。
// 未找到时段头时 begin/end 均为 -1。
void findDefaultSection(const QStringList &lines, int *begin, int *end)
{
    *begin = -1;
    *end = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (!isDefaultSectionHeader(lines.at(i))) {
            continue;
        }
        int j = i + 1;
        while (j < lines.size() && !isSectionHeader(lines.at(j))) {
            ++j;
        }
        *begin = i + 1;
        *end = j;
        return;
    }
}

QStringList splitLines(const QString &content)
{
    return content.isEmpty() ? QStringList() : content.split(QLatin1Char('\n'));
}

} // namespace

bool isValidDesktopId(const QString &desktopId)
{
    if (!desktopId.endsWith(QStringLiteral(".desktop")) || desktopId.size() <= 8) {
        return false;
    }
    for (const QChar ch : desktopId) {
        if (ch == QLatin1Char('/') || ch == QLatin1Char('\\') || ch.isSpace()) {
            return false;
        }
    }
    return true;
}

QString setDirectoryDefault(const QString &content, const QString &desktopId, bool *changed)
{
    if (changed) {
        *changed = false;
    }
    if (!isValidDesktopId(desktopId)) {
        return content;
    }
    const QString keyLine = QString::fromLatin1(kDirectoryKey) + desktopId;
    QStringList lines = splitLines(content);
    int begin = -1;
    int end = -1;
    findDefaultSection(lines, &begin, &end);
    if (begin < 0) {
        if (!lines.isEmpty() && !lines.last().trimmed().isEmpty()) {
            lines.append(QString());
        }
        lines.append(QStringLiteral("[Default Applications]"));
        lines.append(keyLine);
        const QString result = lines.join(QLatin1Char('\n'));
        if (changed) {
            *changed = (result != content);
        }
        return result;
    }

    int found = -1;
    for (int i = begin; i < end; ++i) {
        if (isDirectoryLine(lines.at(i))) {
            found = i;
            break;
        }
    }
    if (found < 0) {
        // 插入到段尾；若文件以换行结束（末尾有空串元素），插在它之前以保留结尾换行。
        int insertAt = end;
        if (insertAt == lines.size() && insertAt > begin && lines.last().isEmpty()) {
            insertAt -= 1;
        }
        lines.insert(insertAt, keyLine);
    } else {
        lines[found] = keyLine;
        for (int i = end - 1; i > found; --i) {
            if (isDirectoryLine(lines.at(i))) {
                lines.removeAt(i);
            }
        }
    }
    const QString result = lines.join(QLatin1Char('\n'));
    if (changed) {
        *changed = (result != content);
    }
    return result;
}

QString clearDirectoryDefault(const QString &content, bool *changed)
{
    if (changed) {
        *changed = false;
    }
    QStringList lines = splitLines(content);
    int begin = -1;
    int end = -1;
    findDefaultSection(lines, &begin, &end);
    if (begin < 0) {
        return content;
    }
    bool removed = false;
    for (int i = end - 1; i >= begin; --i) {
        if (isDirectoryLine(lines.at(i))) {
            lines.removeAt(i);
            removed = true;
        }
    }
    if (!removed) {
        return content;
    }
    if (changed) {
        *changed = true;
    }
    return lines.join(QLatin1Char('\n'));
}

QString directoryDefault(const QString &content)
{
    const QStringList lines = splitLines(content);
    int begin = -1;
    int end = -1;
    findDefaultSection(lines, &begin, &end);
    if (begin < 0) {
        return QString();
    }
    for (int i = begin; i < end; ++i) {
        const QString trimmed = lines.at(i).trimmed();
        if (!trimmed.startsWith(QString::fromLatin1(kDirectoryKey))) {
            continue;
        }
        QString value = trimmed.mid(QString::fromLatin1(kDirectoryKey).size()).trimmed();
        const int semi = value.indexOf(QLatin1Char(';'));
        if (semi >= 0) {
            value = value.left(semi).trimmed();
        }
        return value;
    }
    return QString();
}

bool isDirectoryDefault(const QString &content, const QString &desktopId)
{
    return !desktopId.isEmpty() && directoryDefault(content) == desktopId;
}

} // namespace domain
} // namespace miaolan
