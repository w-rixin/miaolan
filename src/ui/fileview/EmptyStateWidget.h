#pragma once

#include <QWidget>

namespace miaolan {
namespace ui {

// 空目录引导层：覆盖在文件视图上，纯绘制一个线条文件夹图标与提示文字。
// 只在视图无可见条目时显示，不处理鼠标事件（点击穿透到下方视图）。
class EmptyStateWidget : public QWidget
{
    Q_OBJECT

public:
    explicit EmptyStateWidget(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

} // namespace ui
} // miaolan
