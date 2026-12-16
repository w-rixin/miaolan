#pragma once

#include <QPoint>
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QMouseEvent;
class QToolButton;

namespace miaolan {
namespace ui {

class FlatMenuBar;

// 自绘标题栏：菜单栏在左、快捷按钮与窗口控制按钮在右，同一行显示；支持拖动与双击最大化。
class TitleBar : public QWidget
{
    Q_OBJECT

public:
    explicit TitleBar(QWidget *parent = nullptr);

    FlatMenuBar *menuBar() const { return m_menuBar; }
    void addRightWidget(QWidget *widget);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private slots:
    void updateWindowState();
    void toggleMaximize();

private:
    QToolButton *createWindowButton(const QString &iconPath, const QString &tooltip,
                                    const QString &objectName);

    QLabel *m_iconLabel = nullptr;
    FlatMenuBar *m_menuBar = nullptr;
    QHBoxLayout *m_rightLayout = nullptr;
    QToolButton *m_minButton = nullptr;
    QToolButton *m_maxButton = nullptr;
    QToolButton *m_closeButton = nullptr;
    bool m_dragging = false;
    QPoint m_dragOffset;
};

} // namespace ui
} // namespace miaolan
