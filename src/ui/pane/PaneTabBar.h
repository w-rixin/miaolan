#pragma once

#include <QTabBar>

class QResizeEvent;
class QToolButton;

namespace miaolan {
namespace ui {

// 标签栏：新标签页「+」按钮紧跟在最后一个标签之后（而非贴在最右侧）。
class PaneTabBar : public QTabBar
{
    Q_OBJECT

public:
    explicit PaneTabBar(QWidget *parent = nullptr);

    void setAddButton(QToolButton *button);
    void updateAddButtonPosition();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void tabLayoutChange() override;

private:
    QToolButton *m_addButton = nullptr;
};

} // namespace ui
} // namespace miaolan
