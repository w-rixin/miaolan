#pragma once

#include "domain/FileTypes.h"

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace domain {

// 自定义文件类型规则：扩展名 → 类别、主题图标名、行颜色、打开程序与参数模板。
// 用户通过设置界面修改，保存在用户配置（settings.json 的 "fileTypes" 键），不触碰系统 MIME 数据库。
struct FileTypeRule {
    static constexpr int kMaxSuffixLength = 16;
    static constexpr int kMaxIconNameLength = 128;
    static constexpr int kMaxArguments = 32;

    QString suffix;       // 小写扩展名（不含点号）
    FileKind kind = FileKind::Other;
    QString iconName;     // 主题图标名，可空（沿用类别图标）
    QString color;        // 行前景色 #RRGGBB，可空
    QString command;      // 自定义打开命令；空表示使用系统默认程序
    QStringList arguments; // 命令参数模板（%f %d %n %%，同「发送到」）

    // 结构校验（要求字段已规范化）。
    bool isValid() const;
    bool operator==(const FileTypeRule &other) const;
    bool operator!=(const FileTypeRule &other) const { return !(*this == other); }

    QJsonObject toJson() const;
    // 任一字段类型或取值非法时返回默认（无效）规则。
    static FileTypeRule fromJson(const QJsonObject &object);
};

// 规范化：非法输入返回空串（颜色空串表示未设置，需配合 isValidFileTypeColor 判断）。
QString normalizeFileTypeSuffix(const QString &raw);
QString normalizeFileTypeColor(const QString &raw);
bool isValidFileTypeColor(const QString &raw);
bool isValidFileTypeIconName(const QString &raw);

// 类别与 JSON 字符串互转（文件夹不参与自定义规则，解析 folder 失败）。
QString fileKindKey(FileKind kind);
bool fileKindFromKey(const QString &key, FileKind *kind);

// 规范化并校验规则；失败时通过 error 返回中文原因。
bool normalizeFileTypeRule(const FileTypeRule &raw, FileTypeRule *normalized,
                           QString *error = nullptr);

// 进程内生效的自定义类型（由命令层在载入/修改配置后设置，domain::kindOf / typeDescription 读取）。
void setActiveFileTypeRules(const QList<FileTypeRule> &rules);
QList<FileTypeRule> activeFileTypeRules();
bool activeFileTypeRuleForSuffix(const QString &suffix, FileTypeRule *out = nullptr);
bool activeFileTypeRuleForName(const QString &name, FileTypeRule *out = nullptr);

} // namespace domain
} // namespace miaolan
