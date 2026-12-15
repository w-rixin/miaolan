#include "ui/quicksearch/QuickSearchPlaceholder.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

QuickSearchPlaceholder::QuickSearchPlaceholder(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->addStretch(1);

    auto *title = new QLabel(tr("快速检索"), this);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.5);
    title->setFont(titleFont);
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    auto *description = new QLabel(
        tr("将集成秒搜的索引检索：全局文件名检索、类型/大小/时间筛选、结果预览与「打开所在位置」。\n"
           "当前为 M1 占位页，M4 交付。"),
        this);
    description->setAlignment(Qt::AlignCenter);
    description->setWordWrap(true);
    layout->addWidget(description);

    auto *backButton = new QPushButton(tr("返回浏览"), this);
    backButton->setFixedWidth(140);
    connect(backButton, &QPushButton::clicked, this, &QuickSearchPlaceholder::backRequested);
    layout->addSpacing(12);
    layout->addWidget(backButton, 0, Qt::AlignHCenter);
    layout->addStretch(2);
}

} // namespace ui
} // namespace miaolan
