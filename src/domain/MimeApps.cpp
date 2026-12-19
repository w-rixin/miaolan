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

bool isDirectoryLine(const QString &line)
{
    return line.trimmed().startsWith(QString::fromLatin1(kDirectoryKey));
}

bool isSection(const QString &line, const QString &header)
{
    return line.trimmed() == header;
}

// 找到首个指定段；begin 指向段头下一行，end 指向下一个段头或末尾。
// 未找到时段头时 begin/end 均为 -1。
void findSection(const QStringList &lines, const QString &header, int *begin, int *end)
{
    *begin = -1;
    *end = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (!isSection(lines.at(i), header)) {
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

void findDefaultSection(const QStringList &lines, int *begin, int *end)
{
    findSection(lines, QStringLiteral("[Default Applications]"), begin, end);
}

const char kAddedHeader[] = "[Added Associations]";
const char kSemicolon[] = ";";

// 解析 inode/directory 行里的桌面项列表（分号分隔），保留顺序并去重。
QStringList parseDesktopIds(const QString &value)
{
    QStringList ids;
    const QStringList parts = value.split(QLatin1Char(';'), QString::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString id = part.trimmed();
        if (!id.isEmpty() && !ids.contains(id)) {
            ids.append(id);
        }
    }
    return ids;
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

QString addDirectoryAssociation(const QString &content, const QString &desktopId, bool *changed)
{
    if (changed) {
        *changed = false;
    }
    if (!isValidDesktopId(desktopId)) {
        return content;
    }
    QStringList lines = splitLines(content);
    int begin = -1;
    int end = -1;
    findSection(lines, QString::fromLatin1(kAddedHeader), &begin, &end);
    const QString keyLine = QString::fromLatin1(kDirectoryKey);
    if (begin < 0) {
        if (!lines.isEmpty() && !lines.last().trimmed().isEmpty()) {
            lines.append(QString());
        }
        lines.append(QString::fromLatin1(kAddedHeader));
        lines.append(keyLine + desktopId + QString::fromLatin1(kSemicolon));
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
        int insertAt = end;
        if (insertAt == lines.size() && insertAt > begin && lines.last().isEmpty()) {
            insertAt -= 1;
        }
        lines.insert(insertAt, keyLine + desktopId + QString::fromLatin1(kSemicolon));
    } else {
        const QString value = lines.at(found).trimmed().mid(QString::fromLatin1(kDirectoryKey).size());
        QStringList ids = parseDesktopIds(value);
        if (!ids.contains(desktopId)) {
            ids.append(desktopId);
            lines[found] = keyLine + ids.join(QLatin1Char(';')) + QString::fromLatin1(kSemicolon);
        }
    }
    const QString result = lines.join(QLatin1Char('\n'));
    if (changed) {
        *changed = (result != content);
    }
    return result;
}

QString removeDirectoryAssociation(const QString &content, const QString &desktopId, bool *changed)
{
    if (changed) {
        *changed = false;
    }
    if (!isValidDesktopId(desktopId)) {
        return content;
    }
    QStringList lines = splitLines(content);
    int begin = -1;
    int end = -1;
    findSection(lines, QString::fromLatin1(kAddedHeader), &begin, &end);
    if (begin < 0) {
        return content;
    }
    bool removed = false;
    for (int i = end - 1; i >= begin; --i) {
        if (!isDirectoryLine(lines.at(i))) {
            continue;
        }
        const QString value = lines.at(i).trimmed().mid(QString::fromLatin1(kDirectoryKey).size());
        QStringList ids = parseDesktopIds(value);
        if (!ids.contains(desktopId)) {
            continue;
        }
        ids.removeAll(desktopId);
        removed = true;
        const QString keyLine = QString::fromLatin1(kDirectoryKey);
        if (ids.isEmpty()) {
            lines.removeAt(i);
        } else {
            lines[i] = keyLine + ids.join(QLatin1Char(';')) + QString::fromLatin1(kSemicolon);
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

} // namespace domain
} // namespace miaolan
