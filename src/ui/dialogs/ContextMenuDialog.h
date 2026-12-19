#pragma once

#include <QDialog>
#include <QStringList>

class QListWidget;

namespace miaolan {
namespace commands {
class ContextMenuController;
}

namespace ui {

// 右键菜单自定义对话框：列出已注册命令，勾选要附加到文件右键菜单的项。
// 保存时经 ContextMenuController 规范化并持久化；「通过廉勤通发送」等入口可在此开关。
class ContextMenuDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ContextMenuDialog(commands::ContextMenuController *controller,
                               QWidget *parent = nullptr);

private slots:
    void save();
    void resetDefaults();

private:
    commands::ContextMenuController *m_controller = nullptr;
    QListWidget *m_list = nullptr;
};

} // namespace ui
} // namespace miaolan
