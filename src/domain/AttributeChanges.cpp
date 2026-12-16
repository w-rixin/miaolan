#include "domain/AttributeChanges.h"

namespace miaolan {
namespace domain {
namespace {

constexpr quint32 kMaxMode = 07777u;
constexpr qint64 kMaxModifiedSecs = 253402300799LL; // 9999-12-31 23:59:59 UTC
constexpr int kMaxNameLength = 64;

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool hasControlChar(const QString &text)
{
    for (const QChar ch : text) {
        const ushort code = ch.unicode();
        if (code < 0x20 || code == 0x7f) {
            return true;
        }
    }
    return false;
}

bool normalizeAccountName(const QString &raw, const QString &label, QString *out, QString *error)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) {
        return fail(error, QStringLiteral("%1不能为空").arg(label));
    }
    if (trimmed.size() > kMaxNameLength) {
        return fail(error, QStringLiteral("%1名称不能超过 %2 个字符").arg(label).arg(kMaxNameLength));
    }
    if (hasControlChar(trimmed) || trimmed.contains(QLatin1Char('/'))
        || trimmed.contains(QLatin1Char(':')) || trimmed.contains(QLatin1Char(' '))) {
        return fail(error, QStringLiteral("%1名称包含无效字符").arg(label));
    }
    *out = trimmed;
    if (error) {
        error->clear();
    }
    return true;
}

} // namespace

bool normalizeAttributeChanges(const AttributeChanges &raw, AttributeChanges *normalized,
                               QString *error)
{
    if (!normalized) {
        return fail(error, QStringLiteral("输出参数为空"));
    }
    if (!raw.changeMode && !raw.changeOwner && !raw.changeGroup && !raw.changeModified) {
        return fail(error, QStringLiteral("至少需要设置一项要修改的属性"));
    }
    AttributeChanges result;
    if (raw.changeMode) {
        if ((raw.mode & ~kMaxMode) != 0) {
            return fail(error, QStringLiteral("权限位无效（只能在 0000 到 7777 之间）"));
        }
        result.changeMode = true;
        result.mode = raw.mode;
    }
    if (raw.changeOwner) {
        if (!normalizeAccountName(raw.owner, QStringLiteral("所有者"), &result.owner, error)) {
            return false;
        }
        result.changeOwner = true;
    }
    if (raw.changeGroup) {
        if (!normalizeAccountName(raw.group, QStringLiteral("属组"), &result.group, error)) {
            return false;
        }
        result.changeGroup = true;
    }
    if (raw.changeModified) {
        if (raw.modifiedSecs < 0 || raw.modifiedSecs > kMaxModifiedSecs) {
            return fail(error, QStringLiteral("修改时间超出有效范围"));
        }
        result.changeModified = true;
        result.modifiedSecs = raw.modifiedSecs;
    }
    *normalized = result;
    if (error) {
        error->clear();
    }
    return true;
}

} // namespace domain
} // namespace miaolan
