#pragma once

#include <QDialog>

class QLabel;
class QKeySequenceEdit;
class QPushButton;

namespace miaolan {
namespace commands {
class GlobalHotkeyController;
}

namespace ui {

// 全局热键设置对话框：录制组合键、应用后立即抓取生效、可清除停用。
class GlobalHotkeyDialog : public QDialog
{
    Q_OBJECT

public:
    explicit GlobalHotkeyDialog(commands::GlobalHotkeyController *controller,
                                QWidget *parent = nullptr);

private slots:
    void onApply();
    void onClear();

private:
    void updateStatus();

    commands::GlobalHotkeyController *m_controller = nullptr;
    QKeySequenceEdit *m_edit = nullptr;
    QLabel *m_statusLabel = nullptr;
};

} // namespace ui
} // namespace miaolan
