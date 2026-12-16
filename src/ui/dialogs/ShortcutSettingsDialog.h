#pragma once

#include <QDialog>
#include <QString>

class QComboBox;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QVBoxLayout;

namespace miaolan {
namespace commands {
class ShortcutController;
}

namespace ui {

// 快捷键设置对话框：列出全部已注册命令的当前/默认快捷键，
// 选中一行后用按键编辑器录入手势并应用（含冲突校验与恢复默认）。
// 顶部可选择/应用内置或自定义快捷键方案，并支持另存、删除、导入导出。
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
    void onApplyScheme();
    void onSaveScheme();
    void onRemoveScheme();
    void onExport();
    void onImport();

private:
    void buildSchemeRow(QVBoxLayout *layout);
    void reloadSchemeCombo();
    QString currentSchemeId() const;
    QString commandIdAt(int row) const;

    commands::ShortcutController *m_controller = nullptr;
    QLineEdit *m_filterEdit = nullptr;
    QComboBox *m_schemeCombo = nullptr;
    QPushButton *m_applySchemeButton = nullptr;
    QPushButton *m_saveSchemeButton = nullptr;
    QPushButton *m_removeSchemeButton = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_editLabel = nullptr;
    QKeySequenceEdit *m_editor = nullptr;
    QPushButton *m_applyButton = nullptr;
    QPushButton *m_resetButton = nullptr;
    QPushButton *m_resetAllButton = nullptr;
    QPushButton *m_exportButton = nullptr;
    QPushButton *m_importButton = nullptr;
    QPushButton *m_closeButton = nullptr;
    QString m_currentId;
};

} // namespace ui
} // namespace miaolan
