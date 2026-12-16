#pragma once

#include <QWidget>

class QHBoxLayout;
class QIcon;
class QMenu;

namespace miaolan {
namespace ui {

// 平铺菜单栏：每个主菜单是一个扁平文字按钮，点击直接弹出对应 QMenu。
// 用于自绘标题栏，避免原生 QMenuBar 在自定义容器中折叠成单个图标。
class FlatMenuBar : public QWidget
{
    Q_OBJECT

public:
    explicit FlatMenuBar(QWidget *parent = nullptr);

    QMenu *addMenu(const QString &title);
    QMenu *addMenu(const QIcon &icon, const QString &title);

private:
    QMenu *appendMenu(const QString &title);

    QHBoxLayout *m_layout = nullptr;
};

} // namespace ui
} // namespace miaolan
