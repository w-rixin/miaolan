#include "domain/SearchPreset.h"

#include "domain/SearchModels.h"

#include <QJsonValue>
#include <QStringList>

namespace miaolan {
namespace domain {
namespace {

constexpr int kMaxNameLength = 64;
constexpr int kMaxQueryLength = 512;
constexpr int kMaxPathLength = 4096;
constexpr int kMaxTimeDays = 3650;
constexpr qint64 kMaxSizeBytes = 1000000000000LL; // 1 TB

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

bool allDigits(const QString &text)
{
    if (text.isEmpty()) {
        return false;
    }
    for (const QChar ch : text) {
        if (!ch.isDigit() || ch.unicode() > 0x39) {
            return false;
        }
    }
    return true;
}

bool parseSizeCode(const QString &code, QString *error)
{
    if (code.isEmpty()) {
        return true;
    }
    const QStringList parts = code.split(QLatin1Char(','));
    if (parts.size() != 2) {
        return fail(error, QStringLiteral("大小筛选格式无效：%1").arg(code));
    }
    const QString low = parts.at(0).trimmed();
    const QString high = parts.at(1).trimmed();
    if (low.isEmpty() && high.isEmpty()) {
        return fail(error, QStringLiteral("大小筛选不能同时为空"));
    }
    bool lowOk = true;
    bool highOk = true;
    qint64 lowValue = 0;
    qint64 highValue = 0;
    if (!low.isEmpty()) {
        if (!allDigits(low)) {
            return fail(error, QStringLiteral("大小筛选格式无效：%1").arg(code));
        }
        lowValue = low.toLongLong(&lowOk);
    }
    if (!high.isEmpty()) {
        if (!allDigits(high)) {
            return fail(error, QStringLiteral("大小筛选格式无效：%1").arg(code));
        }
        highValue = high.toLongLong(&highOk);
    }
    if (!lowOk || !highOk || lowValue > kMaxSizeBytes || highValue > kMaxSizeBytes) {
        return fail(error, QStringLiteral("大小筛选数值超出范围：%1").arg(code));
    }
    if (!low.isEmpty() && !high.isEmpty() && lowValue > highValue) {
        return fail(error, QStringLiteral("大小筛选下限不能大于上限：%1").arg(code));
    }
    return true;
}

bool parseTimeCode(const QString &code, QString *error)
{
    if (code.isEmpty() || code == QLatin1String("today")) {
        return true;
    }
    if (!allDigits(code)) {
        return fail(error, QStringLiteral("时间筛选格式无效：%1").arg(code));
    }
    bool ok = true;
    const qint64 days = code.toLongLong(&ok);
    if (!ok || days <= 0 || days > kMaxTimeDays) {
        return fail(error, QStringLiteral("时间筛选天数超出范围（1–%1）：%2")
                               .arg(kMaxTimeDays)
                               .arg(code));
    }
    return true;
}

bool readStringField(const QJsonObject &object, const QString &key, QString *out,
                     QString *error)
{
    const QJsonValue value = object.value(key);
    if (value.isUndefined() || value.isNull()) {
        out->clear();
        return true;
    }
    if (!value.isString()) {
        return fail(error, QStringLiteral("搜索条件字段类型错误：%1").arg(key));
    }
    *out = value.toString();
    return true;
}

} // namespace

bool normalizeSearchPreset(const SearchPreset &raw, SearchPreset *normalized, QString *error)
{
    if (!normalized) {
        return fail(error, QStringLiteral("搜索条件输出参数为空"));
    }
    SearchPreset out;
    out.name = raw.name.trimmed();
    if (out.name.isEmpty() || out.name.size() > kMaxNameLength
        || hasControlChar(out.name)) {
        return fail(error, QStringLiteral("搜索名称不能为空、不超过 %1 个字符且不含控制字符")
                               .arg(kMaxNameLength));
    }
    out.query = raw.query.trimmed();
    if (out.query.size() > kMaxQueryLength || hasControlChar(out.query)) {
        return fail(error, QStringLiteral("搜索关键词不能超过 %1 个字符且不含控制字符")
                               .arg(kMaxQueryLength));
    }
    out.typeCategory = raw.typeCategory.trimmed();
    if (!isValidTypeCategory(out.typeCategory)) {
        return fail(error, QStringLiteral("未知的类型分类：%1").arg(out.typeCategory));
    }
    out.sizeCode = raw.sizeCode.trimmed();
    if (!parseSizeCode(out.sizeCode, error)) {
        return false;
    }
    out.timeCode = raw.timeCode.trimmed();
    if (!parseTimeCode(out.timeCode, error)) {
        return false;
    }
    out.pathPrefix = raw.pathPrefix.trimmed();
    if (!out.pathPrefix.isEmpty()) {
        if (!out.pathPrefix.startsWith(QLatin1Char('/')) || out.pathPrefix.size() > kMaxPathLength
            || hasControlChar(out.pathPrefix)) {
            return fail(error, QStringLiteral("限定目录必须是以 / 开头的绝对路径"));
        }
        while (out.pathPrefix.size() > 1 && out.pathPrefix.endsWith(QLatin1Char('/'))) {
            out.pathPrefix.chop(1);
        }
    }
    *normalized = out;
    if (error) {
        error->clear();
    }
    return true;
}

QJsonObject searchPresetToJson(const SearchPreset &preset)
{
    QJsonObject object;
    object.insert(QStringLiteral("name"), preset.name);
    object.insert(QStringLiteral("query"), preset.query);
    object.insert(QStringLiteral("typeCategory"), preset.typeCategory);
    object.insert(QStringLiteral("sizeCode"), preset.sizeCode);
    object.insert(QStringLiteral("timeCode"), preset.timeCode);
    object.insert(QStringLiteral("pathPrefix"), preset.pathPrefix);
    return object;
}

bool searchPresetFromJson(const QJsonObject &object, SearchPreset *preset, QString *error)
{
    if (!preset) {
        return fail(error, QStringLiteral("搜索条件输出参数为空"));
    }
    SearchPreset raw;
    if (!readStringField(object, QStringLiteral("name"), &raw.name, error)
        || !readStringField(object, QStringLiteral("query"), &raw.query, error)
        || !readStringField(object, QStringLiteral("typeCategory"), &raw.typeCategory, error)
        || !readStringField(object, QStringLiteral("sizeCode"), &raw.sizeCode, error)
        || !readStringField(object, QStringLiteral("timeCode"), &raw.timeCode, error)
        || !readStringField(object, QStringLiteral("pathPrefix"), &raw.pathPrefix, error)) {
        return false;
    }
    return normalizeSearchPreset(raw, preset, error);
}

} // namespace domain
} // namespace miaolan
