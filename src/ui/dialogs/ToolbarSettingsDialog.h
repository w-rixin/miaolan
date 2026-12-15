#pragma once

#include <QDialog>
#include <QString>

class QListWidget;
class QPushButton;

namespace miaolan {
namespace commands {
class ToolbarController;
}

namespace ui {

// 工具栏设置对话框：左侧可用命令、右侧当前工具栏顺序；
// 支持添加/移除/上移下移/分隔线/恢复默认，每次操作即时落盘。
class ToolbarSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ToolbarSettingsDialog(commands::ToolbarController *controller,
                                   QWidget *parent = nullptr);

private slots:
    void reloadLists();
    void onAdd();
    void onAddSeparator();
    void onRemove();
    void onMoveUp();
    void onMoveDown();
    void onReset();

private:
    void selectToolbarRow(int row);
    void showError(const QString &error);

    commands::ToolbarController *m_controller = nullptr;
    QListWidget *m_availableList = nullptr;
    QListWidget *m_toolbarList = nullptr;
    QPushButton *m_addButton = nullptr;
    QPushButton *m_addSeparatorButton = nullptr;
    QPushButton *m_removeButton = nullptr;
    QPushButton *m_upButton = nullptr;
    QPushButton *m_downButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QPushButton *m_closeButton = nullptr;
};

} // namespace ui
} // namespace miaolan
