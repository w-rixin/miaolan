#pragma once

#include <QDialog>
#include <QStringList>

class QKeyEvent;
class QLineEdit;
class QListWidget;
class QLabel;

namespace miaolan {
namespace commands {
class CommandRegistry;
}

namespace ui {

// 命令面板：输入框模糊匹配命令标题/ID，上下键选择、回车执行，Esc 关闭。
// 命令数据来自命令注册表，UI 只做展示与触发，不写业务。
class CommandPaletteDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CommandPaletteDialog(commands::CommandRegistry *registry, QWidget *parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onTextChanged(const QString &text);
    void executeAndClose();

private:
    void rebuildList(const QString &needle);
    QString currentCommandId() const;

    commands::CommandRegistry *m_registry = nullptr;
    // 全部命令的 (标题, ID)；标题用于显示与匹配，ID 用于执行。
    QStringList m_titles;
    QStringList m_ids;
    // 当前过滤后列表里每一行对应的命令 ID。
    QStringList m_visibleIds;
    QLineEdit *m_search = nullptr;
    QListWidget *m_list = nullptr;
    QLabel *m_hint = nullptr;
};

} // namespace ui
} // namespace miaolan
