#pragma once

#include <QPoint>
#include <QTabBar>

class QMouseEvent;
class QResizeEvent;
class QToolButton;

namespace miaolan {
namespace ui {

// 标签栏：新标签页「+」按钮紧跟在最后一个标签之后（而非贴在最右侧）；
// 支持按住标签左右拖动排序（自身处理，不触发标签激活切换）。
class PaneTabBar : public QTabBar
{
    Q_OBJECT

public:
    explicit PaneTabBar(QWidget *parent = nullptr);

    void setAddButton(QToolButton *button);
    void updateAddButtonPosition();

signals:
    // 双击标签栏空白处（非标签区域）。
    void emptyDoubleClicked();
    // 拖拽标签排序：从 from 位置移动到 to 位置。
    void tabReorderRequested(int from, int to);
    // 标签被拖出本栏（释放点不在本标签栏内）：携带被拖标签索引与全局释放坐标。
    void tabDroppedOutside(int index, const QPoint &globalPos);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void tabLayoutChange() override;

private:
    QToolButton *m_addButton = nullptr;
    int m_pressIndex = -1;
    QPoint m_pressPos;
    bool m_dragging = false;
};

} // namespace ui
} // namespace miaolan
