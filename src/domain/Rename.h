#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace domain {

// 批量重命名规则：
//   nameTemplate  名称模板，支持 {name} 基名、{ext} 含点扩展名、{n}/{n:3} 计数器、{date} 日期，
//                 {{ 与 }} 表示字面花括号；为空时保留（正则替换后的）原基名与扩展名。
//   useRegex      先对基名做正则替换，再展开模板。
//   startNumber/step 计数器初值与步长（按输入顺序逐项递增）。
struct RenameRule {
    QString nameTemplate;
    bool useRegex = false;
    QString regexPattern;
    QString regexReplacement;
    bool regexCaseInsensitive = false;
    int startNumber = 1;
    int step = 1;
};

// 单个项目的重命名结果：error 非空表示该项非法；changed 表示新旧名称不同。
struct RenameItem {
    QString oldName;
    QString newName;
    QString error;
    bool changed = false;
};

// 整个批次的计划：ruleError 为规则级错误（如正则非法）；items 与输入顺序一致。
struct RenamePlan {
    QString ruleError;
    QList<RenameItem> items;

    bool hasErrors() const;
    int changedCount() const;
    bool executable() const;
};

} // namespace domain
} // namespace miaolan
