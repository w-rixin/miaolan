#pragma once

#include <QDialog>
#include <QString>

class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace miaolan {
namespace commands {
class ShortcutController;
}

namespace ui {

// 快捷键设置对话框：列出全部已注册命令的当前/默认快捷键，
// 选中一行后用按键编辑器录入手势并应用（含冲突校验与恢复默认）。
class ShortcutSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ShortcutSettingsDialog(commands::ShortcutController *controller,
                                    QWidget *parent = nullptr);

private slots:
    void reloadTable();
    void onSelectionChanged();
    void onApply();
    void onReset();
    void onResetAll();

private:
    QString commandIdAt(int row) const;

    commands::ShortcutController *m_controller = nullptr;
    QLineEdit *m_filterEdit = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_editLabel = nullptr;
    QKeySequenceEdit *m_editor = nullptr;
    QPushButton *m_applyButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QPushButton *m_resetAllButton = nullptr;
    QPushButton *m_closeButton = nullptr;
    QString m_currentId;
};

} // namespace ui
} // namespace miaolan
