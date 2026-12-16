#include "infra/NameFilter.h"

#include "infra/WildcardMatcher.h"

#include <QRegularExpression>
#include <QStringList>

namespace miaolan {
namespace infra {
namespace {

// 单个匹配单元：/正则/、通配符、纯子串（保持历史行为）。
bool matchOne(const QString &name, const QString &needle)
{
    const QString trimmed = needle.trimmed();
    if (trimmed.isEmpty()) {
        return true;
    }
    if (trimmed.size() >= 2 && trimmed.startsWith(QLatin1Char('/'))
        && trimmed.endsWith(QLatin1Char('/'))) {
        const QString body = trimmed.mid(1, trimmed.size() - 2);
        if (body.isEmpty()) {
            return true;
        }
        const QRegularExpression re(body, QRegularExpression::CaseInsensitiveOption);
        if (!re.isValid()) {
            return name.contains(body, Qt::CaseInsensitive);
        }
        return re.match(name).hasMatch();
    }
    if (trimmed.contains(QLatin1Char('*')) || trimmed.contains(QLatin1Char('?'))) {
        return wildcardMatch(name, trimmed, true);
    }
    return name.contains(trimmed, Qt::CaseInsensitive);
}

// 按空白拆词（多个词为“与”关系）；英文双引号/中文弯引号内的空白保留为一个整体。
QStringList splitNeedles(const QString &pattern)
{
    QStringList result;
    QString current;
    bool inQuote = false;
    for (int i = 0; i < pattern.size(); ++i) {
        const QChar ch = pattern.at(i);
        if (ch == QLatin1Char('"') || ch == QChar(0x201C) || ch == QChar(0x201D)) {
            inQuote = !inQuote;
            continue;
        }
        if (ch.isSpace() && !inQuote) {
            if (!current.isEmpty()) {
                result.append(current);
                current.clear();
            }
            continue;
        }
        current.append(ch);
    }
    if (!current.isEmpty()) {
        result.append(current);
    }
    return result;
}

} // namespace

bool matchesNameFilter(const QString &name, const QString &pattern)
{
    const QString trimmed = pattern.trimmed();
    if (trimmed.isEmpty()) {
        return true;
    }
    // 整体是 /正则/ 时不拆分，保证正则内部空白可用。
    if (trimmed.size() >= 2 && trimmed.startsWith(QLatin1Char('/'))
        && trimmed.endsWith(QLatin1Char('/'))) {
        return matchOne(name, trimmed);
    }
    const QStringList needles = splitNeedles(trimmed);
    if (needles.isEmpty()) {
        return true;
    }
    for (const QString &needle : needles) {
        if (!matchOne(name, needle)) {
            return false;
        }
    }
    return true;
}

} // namespace infra
} // namespace miaolan
