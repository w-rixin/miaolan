#pragma once

#include <QDialog>
#include <QVector>

class QCheckBox;
class QListWidget;

namespace miaolan {
namespace commands {
class PaneController;
}

namespace ui {

// 详情视图列设置：调整列显示顺序、勾选显示/隐藏列。
// 通过 PaneController 读写当前标签的列配置，UI 不直接操作视图。
class ColumnSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ColumnSettingsDialog(commands::PaneController *controller, QWidget *parent = nullptr);

private slots:
    void moveUp();
    void moveDown();
    void apply();

private:
    void rebuildList();
    QVector<int> controllerHiddenColumns() const;
    static QString columnTitle(int column);

    commands::PaneController *m_controller = nullptr;
    QVector<int> m_order;
    QListWidget *m_list = nullptr;
};

} // namespace ui
} // namespace miaolan
