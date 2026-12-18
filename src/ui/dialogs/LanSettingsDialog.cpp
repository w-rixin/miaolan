#include "ui/dialogs/LanSettingsDialog.h"

#include "commands/LanController.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

LanSettingsDialog::LanSettingsDialog(commands::LanController *controller, QWidget *parent)
    : QDialog(parent),
      m_controller(controller)
{
    setWindowTitle(tr("局域网快传设置"));
    auto *root = new QVBoxLayout(this);
    auto *note = new QLabel(tr("局域网内发现即可发送，无需 PIN 或配对；收到文件默认自动落盘。"), this);
    note->setWordWrap(true);
    root->addWidget(note);

    auto *form = new QFormLayout();
    m_userNameEdit = new QLineEdit(m_controller ? m_controller->userName() : QString(), this);
    m_userNameEdit->setPlaceholderText(tr("例如：张三，对方设备将优先显示此名称"));
    form->addRow(tr("本机用户名（对方看到）"), m_userNameEdit);

    m_nameEdit = new QLineEdit(m_controller ? m_controller->displayName() : QString(), this);
    form->addRow(tr("设备昵称（未设用户名时显示）"), m_nameEdit);

    auto *inboxRow = new QHBoxLayout();
    m_inboxEdit = new QLineEdit(m_controller ? m_controller->inboxDir() : QString(), this);
    m_inboxEdit->setReadOnly(true);
    m_browseButton = new QPushButton(tr("浏览…"), this);
    connect(m_browseButton, &QPushButton::clicked, this, &LanSettingsDialog::chooseInboxDir);
    inboxRow->addWidget(m_inboxEdit, 1);
    inboxRow->addWidget(m_browseButton);
    form->addRow(tr("接收目录"), inboxRow);

    auto *autoNote = new QLabel(tr("收到文件默认自动落盘到接收目录（无需配对或审批）"), this);
    form->addRow(QString(), autoNote);

    m_notifyCheck = new QCheckBox(tr("收到文件时显示通知"), this);
    m_notifyCheck->setChecked(!m_controller || m_controller->notify());
    form->addRow(QString(), m_notifyCheck);

    m_concurrentSpin = new QSpinBox(this);
    m_concurrentSpin->setRange(1, 8);
    m_concurrentSpin->setValue(m_controller ? m_controller->maxConcurrent() : 2);
    form->addRow(tr("同时传输任务数"), m_concurrentSpin);

    m_udpSpin = new QSpinBox(this);
    m_udpSpin->setRange(1024, 65535);
    m_udpSpin->setValue(m_controller ? m_controller->udpPort() : 28716);
    form->addRow(tr("发现端口（UDP，重启生效）"), m_udpSpin);

    m_tcpSpin = new QSpinBox(this);
    m_tcpSpin->setRange(1024, 65535);
    m_tcpSpin->setValue(m_controller ? m_controller->tcpPort() : 28715);
    form->addRow(tr("传输端口（TCP，重启生效）"), m_tcpSpin);

    root->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &LanSettingsDialog::acceptChanges);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

void LanSettingsDialog::chooseInboxDir()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, tr("选择接收目录"), m_inboxEdit->text());
    if (!dir.isEmpty()) {
        m_inboxEdit->setText(dir);
    }
}

void LanSettingsDialog::acceptChanges()
{
    if (m_controller) {
        m_controller->setUserName(m_userNameEdit->text());
        m_controller->setDisplayName(m_nameEdit->text());
        m_controller->setInboxDir(m_inboxEdit->text());
        m_controller->setNotify(m_notifyCheck->isChecked());
        m_controller->setMaxConcurrent(m_concurrentSpin->value());
        m_controller->setPorts(static_cast<quint16>(m_udpSpin->value()),
                               static_cast<quint16>(m_tcpSpin->value()));
    }
    accept();
}

} // namespace ui
} // namespace miaolan
