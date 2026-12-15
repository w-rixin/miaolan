#include "infra/NameFilter.h"

#include "infra/WildcardMatcher.h"

#include <QRegularExpression>

namespace miaolan {
namespace infra {

bool matchesNameFilter(const QString &name, const QString &pattern)
{
    const QString trimmed = pattern.trimmed();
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

} // namespace infra
} // namespace miaolan
