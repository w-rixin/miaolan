#pragma once

#include <QString>

class QComboBox;

namespace miaolan {
namespace ui {

// 类型筛选下拉的统一构建与读取：项为「全部类型」+ domain::searchTypeCategories()
// 的中文标签，itemData 存分类代码（空串表示全部）。检索页、递归查找与浏览页共用，
// 保证三处顺序、文案与取值完全一致。
void populateTypeFilterCombo(QComboBox *combo);

// 当前选中的分类代码；未选中或下拉为空时返回空串。
QString currentTypeFilter(const QComboBox *combo);

} // namespace ui
} // namespace miaolan
