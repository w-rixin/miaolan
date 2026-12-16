#include "ui/dialogs/GlobalHotkeyDialog.h"

#include "commands/GlobalHotkeyController.h"

#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

GlobalHotkeyDialog::GlobalHotkeyDialog(commands::GlobalHotkeyController *controller,
                                       QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("全局热键"));
    resize(440, 200);

    auto *layout = new QVBoxLayout(this);
    auto *hint = new QLabel(
        tr("设置一个全局快捷键，在任意应用中按下即可把秒览窗口唤起到前台。"
           "支持字母、数字、F1–F24 与常用功能键；除功能键外需搭配 Ctrl、Alt 或 Super。"
           "全局热键仅在 X11 桌面生效。"),
        this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *editRow = new QHBoxLayout();
    editRow->addWidget(new QLabel(tr("热键："), this));
    m_edit = new QKeySequenceEdit(this);
    editRow->addWidget(m_edit, 1);
    layout->addLayout(editRow);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    layout->addWidget(m_statusLabel);
    layout->addStretch(1);

    auto *buttonRow = new QHBoxLayout();
    auto *applyButton = new QPushButton(tr("应用"), this);
    applyButton->setDefault(true);
    buttonRow->addWidget(applyButton);
    auto *clearButton = new QPushButton(tr("清除热键"), this);
    buttonRow->addWidget(clearButton);
    buttonRow->addStretch(1);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    buttonRow->addWidget(closeButton);
    layout->addLayout(buttonRow);

    connect(applyButton, &QPushButton::clicked, this, &GlobalHotkeyDialog::onApply);
    connect(clearButton, &QPushButton::clicked, this, &GlobalHotkeyDialog::onClear);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);

    if (m_controller) {
        m_edit->setKeySequence(m_controller->currentSequence());
    }
    updateStatus();
}

void GlobalHotkeyDialog::updateStatus()
{
    if (!m_controller) {
        m_statusLabel->setText(tr("全局热键组件不可用。"));
        return;
    }
    if (m_controller->shortcutText().isEmpty()) {
        m_statusLabel->setText(tr("当前未启用全局热键。"));
    } else if (m_controller->isActive()) {
        m_statusLabel->setText(tr("已生效：%1").arg(m_controller->shortcutText()));
    } else {
        m_statusLabel->setText(
            tr("当前配置为 %1，但尚未生效（可能被其他程序占用、当前不是 X11 桌面，"
               "或组合不受支持）。")
                .arg(m_controller->shortcutText()));
    }
}

void GlobalHotkeyDialog::onApply()
{
    if (!m_controller) {
        return;
    }
    const QKeySequence sequence = m_edit->keySequence();
    if (sequence.isEmpty()) {
        if (!m_controller->clearShortcut()) {
            updateStatus();
        }
        return;
    }
    QString error;
    if (!m_controller->setShortcut(sequence, &error)) {
        QMessageBox::warning(this, tr("设置全局热键失败"),
                             error.isEmpty() ? tr("无法注册全局热键") : error);
        updateStatus();
        return;
    }
    updateStatus();
}

void GlobalHotkeyDialog::onClear()
{
    m_edit->clear();
    if (!m_controller) {
        updateStatus();
        return;
    }
    QString error;
    if (!m_controller->clearShortcut(&error)) {
        QMessageBox::warning(this, tr("清除全局热键失败"),
                             error.isEmpty() ? tr("操作失败") : error);
    }
    updateStatus();
}

} // namespace ui
} // namespace miaolan
