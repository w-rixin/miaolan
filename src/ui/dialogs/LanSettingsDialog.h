#pragma once

#include <QDialog>

class QCheckBox;
class QLineEdit;
class QPushButton;
class QSpinBox;

namespace miaolan {
namespace commands {
class LanController;
}
namespace ui {

// 局域网快传设置：本机用户名/设备昵称、接收目录、通知、并发数与端口。
// 局域网即信任边界，不设 PIN / 配对 / 信任列表相关项。
class LanSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LanSettingsDialog(commands::LanController *controller, QWidget *parent = nullptr);

private slots:
    void chooseInboxDir();
    void acceptChanges();

private:
    commands::LanController *m_controller = nullptr;
    QLineEdit *m_userNameEdit = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_inboxEdit = nullptr;
    QPushButton *m_browseButton = nullptr;
    QCheckBox *m_notifyCheck = nullptr;
    QSpinBox *m_concurrentSpin = nullptr;
    QSpinBox *m_udpSpin = nullptr;
    QSpinBox *m_tcpSpin = nullptr;
};

} // namespace ui
} // namespace miaolan
