#pragma once

#include <QDialog>
#include <QString>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;

namespace miaolan {
namespace commands {
class FileTypeController;
}

namespace ui {

// 文件类型编辑器：左侧自定义规则列表，右侧编辑扩展名、类别、图标、行颜色、打开命令与参数模板。
// 修改即时写入用户配置并应用到分类/图标/颜色/打开行为。
class FileTypeSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit FileTypeSettingsDialog(commands::FileTypeController *controller,
                                    QWidget *parent = nullptr);

private slots:
    void reload();
    void onSelectionChanged();
    void onNew();
    void onBrowseCommand();
    void onPickColor();
    void onSave();
    void onDelete();
    void onClearAll();

private:
    void fillForm(const QString &suffix);
    void clearForm();
    void selectSuffix(const QString &suffix);
    QStringList formArguments() const;
    void updateButtons();
    void showError(const QString &title, const QString &error);

    commands::FileTypeController *m_controller = nullptr;
    QString m_editingSuffix;
    QListWidget *m_list = nullptr;
    QLineEdit *m_suffixEdit = nullptr;
    QComboBox *m_kindCombo = nullptr;
    QLineEdit *m_iconEdit = nullptr;
    QLineEdit *m_colorEdit = nullptr;
    QLineEdit *m_commandEdit = nullptr;
    QPlainTextEdit *m_argsEdit = nullptr;
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QLabel *m_modeLabel = nullptr;
};

} // namespace ui
} // namespace miaolan
