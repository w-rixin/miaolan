#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;

namespace miaolan {
namespace commands {
class SendToController;
}
namespace domain {
struct SendToTarget;
}

namespace ui {

// 「发送到」目标管理对话框：左侧目标列表，右侧名称/命令/参数模板表单，
// 支持新增、修改、删除（即时写入设置）。
class SendTargetsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SendTargetsDialog(commands::SendToController *controller,
                               QWidget *parent = nullptr);

private slots:
    void reload();
    void onSelectionChanged();
    void onNew();
    void onBrowse();
    void onSave();
    void onDelete();

private:
    void fillForm(const domain::SendToTarget &target);
    void clearForm();
    void selectId(const QString &id);
    QStringList formArguments() const;
    void updateButtons();
    void showError(const QString &title, const QString &error);

    commands::SendToController *m_controller = nullptr;
    QString m_editingId;
    QListWidget *m_list = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_commandEdit = nullptr;
    QPlainTextEdit *m_argsEdit = nullptr;
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QLabel *m_modeLabel = nullptr;
};

} // namespace ui
} // namespace miaolan
