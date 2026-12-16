#pragma once

#include <QJsonObject>
#include <QString>

namespace miaolan {
namespace domain {

// 已保存的搜索条件：关键词 + 类型/大小/时间筛选代码 + 可选限定目录前缀。
// sizeCode 形如 "min,max"（两侧均可留空），timeCode 为 ""、"today" 或天数。
struct SearchPreset {
    QString name;
    QString query;
    QString typeCategory;
    QString sizeCode;
    QString timeCode;
    QString pathPrefix;
};

// 去空白、校验并规范化（路径前缀去除多余尾部斜杠）；非法时返回 false 并填写中文错误。
bool normalizeSearchPreset(const SearchPreset &raw, SearchPreset *normalized,
                           QString *error = nullptr);

QJsonObject searchPresetToJson(const SearchPreset &preset);
bool searchPresetFromJson(const QJsonObject &object, SearchPreset *preset,
                          QString *error = nullptr);

} // namespace domain
} // namespace miaolan
