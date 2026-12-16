#pragma once

#include <QDialog>

class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;

namespace miaolan {
namespace commands {
class ScriptController;
}

namespace ui {

// 脚本扩展对话框（评估版）：编辑/载入 JavaScript、手动执行并查看日志输出。
// 未以 MIAOLAN_ENABLE_SCRIPTING=ON 编译时给出说明并禁用编辑与运行。
class ScriptDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ScriptDialog(commands::ScriptController *controller, QWidget *parent = nullptr);

private slots:
    void onOpenFile();
    void onRun();
    void onOutput(const QString &line);
    void onClearOutput();

private:
    void appendOutput(const QString &line);

    commands::ScriptController *m_controller = nullptr;
    QPlainTextEdit *m_editor = nullptr;
    QListWidget *m_output = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_runButton = nullptr;
};

} // namespace ui
} // namespace miaolan
