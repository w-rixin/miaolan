#include "infra/WildcardMatcher.h"

#include <QRegularExpression>

namespace miaolan {
namespace infra {

QString wildcardToRegexPattern(const QString &pattern)
{
    QString result;
    result.reserve(pattern.size() * 2);
    for (const QChar ch : pattern) {
        if (ch == QLatin1Char('*')) {
            result += QStringLiteral(".*");
        } else if (ch == QLatin1Char('?')) {
            result += QStringLiteral(".");
        } else {
            result += QRegularExpression::escape(QString(ch));
        }
    }
    return result;
}

bool wildcardMatch(const QString &text, const QString &pattern, bool caseInsensitive)
{
    if (pattern.isEmpty()) {
        return true;
    }
    const QString expression =
        QStringLiteral("^%1$").arg(wildcardToRegexPattern(pattern));
    const QRegularExpression re(
        expression, caseInsensitive ? QRegularExpression::CaseInsensitiveOption
                                    : QRegularExpression::NoPatternOption);
    if (!re.isValid()) {
        return false;
    }
    return re.match(text).hasMatch();
}

} // namespace infra
} // namespace miaolan
