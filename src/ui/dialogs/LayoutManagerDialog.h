#pragma once

#include <QDialog>
#include <QString>

class QPushButton;
class QTreeWidget;

namespace miaolan {
namespace commands {
class LayoutController;
}

namespace ui {

// 布局管理对话框：列出已保存的命名布局（名称 / 摘要），
// 支持切换、用当前工作区覆盖、重命名与删除。
class LayoutManagerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LayoutManagerDialog(commands::LayoutController *controller,
                                 QWidget *parent = nullptr);

private slots:
    void reload();
    void onApply();
    void onOverwrite();
    void onRename();
    void onRemove();

private:
    QString selectedName() const;
    void selectName(const QString &name);
    void updateButtons();
    void showError(const QString &title, const QString &error);

    commands::LayoutController *m_controller = nullptr;
    QTreeWidget *m_tree = nullptr;
    QPushButton *m_applyButton = nullptr;
    QPushButton *m_overwriteButton = nullptr;
    QPushButton *m_renameButton = nullptr;
    QPushButton *m_removeButton = nullptr;
};

} // namespace ui
} // namespace miaolan
