#pragma once

#include <QLineEdit>
#include <QString>

namespace miaolan {
namespace ui {

// 内联重命名编辑器初始化：默认选中主文件名部分（不含最后一个扩展名），
// 目录/无扩展名/点开头隐藏文件整体选中。
inline void selectBaseNamePart(QLineEdit *line)
{
    if (!line) {
        return;
    }
    const QString text = line->text();
    const int dot = text.lastIndexOf(QLatin1Char('.'));
    if (dot > 0) {
        line->setSelection(0, dot);
    } else {
        line->selectAll();
    }
}

} // namespace ui
} // namespace miaolan
