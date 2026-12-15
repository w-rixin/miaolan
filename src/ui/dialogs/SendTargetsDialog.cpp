#include "ui/dialogs/SendTargetsDialog.h"

#include "commands/SendToController.h"
#include "domain/SendToTarget.h"

#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

SendTargetsDialog::SendTargetsDialog(commands::SendToController *controller, QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("管理发送目标"));
    resize(680, 500);

    auto *layout = new QVBoxLayout(this);
    auto *hint = new QLabel(
        tr("「发送到」菜单可把选中的文件/文件夹交给外部程序处理。"
           "每行一个参数，可用占位符：%f 选中的路径、%d 当前目录、%n 首个选中项名称、%% 百分号；"
           "参数中未写 %f 时会自动在末尾追加所有选中路径。"),
        this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *body = new QHBoxLayout();
    auto *left = new QVBoxLayout();
    m_list = new QListWidget(this);
    m_list->setMinimumWidth(170);
    left->addWidget(m_list, 1);
    auto *listButtons = new QHBoxLayout();
    auto *newButton = new QPushButton(tr("新增"), this);
    listButtons->addWidget(newButton);
    m_deleteButton = new QPushButton(tr("删除"), this);
    listButtons->addWidget(m_deleteButton);
    listButtons->addStretch(1);
    left->addLayout(listButtons);
    body->addLayout(left, 1);

    auto *right = new QVBoxLayout();
    auto *form = new QFormLayout();
    m_nameEdit = new QLineEdit(this);
    form->addRow(tr("名称："), m_nameEdit);
    auto *commandRow = new QHBoxLayout();
    m_commandEdit = new QLineEdit(this);
    m_commandEdit->setPlaceholderText(tr("可执行文件路径或命令名，如 kate、/usr/bin/xdg-open"));
    commandRow->addWidget(m_commandEdit, 1);
    auto *browseButton = new QPushButton(tr("浏览…"), this);
    commandRow->addWidget(browseButton);
    form->addRow(tr("命令："), commandRow);
    right->addLayout(form);
    right->addWidget(new QLabel(tr("参数模板（每行一个）："), this));
    m_argsEdit = new QPlainTextEdit(this);
    m_argsEdit->setPlaceholderText(QStringLiteral("%f"));
    right->addWidget(m_argsEdit, 1);
    body->addLayout(right, 2);
    layout->addLayout(body, 1);

    auto *footer = new QHBoxLayout();
    m_modeLabel = new QLabel(this);
    footer->addWidget(m_modeLabel);
    footer->addStretch(1);
    m_saveButton = new QPushButton(tr("保存"), this);
    m_saveButton->setDefault(true);
    footer->addWidget(m_saveButton);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    footer->addWidget(closeButton);
    layout->addLayout(footer);

    connect(m_list, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *, QListWidgetItem *) { onSelectionChanged(); });
    connect(newButton, &QPushButton::clicked, this, &SendTargetsDialog::onNew);
    connect(browseButton, &QPushButton::clicked, this, &SendTargetsDialog::onBrowse);
    connect(m_saveButton, &QPushButton::clicked, this, &SendTargetsDialog::onSave);
    connect(m_deleteButton, &QPushButton::clicked, this, &SendTargetsDialog::onDelete);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    if (m_controller) {
        connect(m_controller, &commands::SendToController::targetsChanged, this,
                &SendTargetsDialog::reload);
    }

    clearForm();
    reload();
}

void SendTargetsDialog::reload()
{
    if (!m_controller) {
        return;
    }
    const QString keep = m_editingId;
    bool keepFound = false;
    {
        const QSignalBlocker blocker(m_list);
        m_list->clear();
        const QList<domain::SendToTarget> targets = m_controller->targets();
        for (const domain::SendToTarget &target : targets) {
            auto *item = new QListWidgetItem(target.name, m_list);
            item->setData(Qt::UserRole, target.id);
            item->setToolTip(target.command);
            if (target.id == keep) {
                keepFound = true;
            }
        }
        if (m_list->count() == 0) {
            auto *empty = new QListWidgetItem(tr("（暂无发送目标）"), m_list);
            empty->setFlags(Qt::NoItemFlags);
        }
    }
    if (!keep.isEmpty() && !keepFound) {
        m_editingId.clear();
        clearForm();
    }
    updateButtons();
}

void SendTargetsDialog::fillForm(const domain::SendToTarget &target)
{
    m_nameEdit->setText(target.name);
    m_commandEdit->setText(target.command);
    m_argsEdit->setPlainText(target.arguments.join(QLatin1Char('\n')));
    m_modeLabel->setText(tr("正在编辑：%1").arg(target.name));
}

void SendTargetsDialog::clearForm()
{
    m_nameEdit->clear();
    m_commandEdit->clear();
    m_argsEdit->clear();
    m_modeLabel->setText(tr("新建发送目标"));
}

void SendTargetsDialog::selectId(const QString &id)
{
    for (int row = 0; row < m_list->count(); ++row) {
        QListWidgetItem *item = m_list->item(row);
        if (item && item->data(Qt::UserRole).toString() == id) {
            m_list->setCurrentItem(item);
            break;
        }
    }
}

void SendTargetsDialog::updateButtons()
{
    const bool hasSelection = !m_editingId.isEmpty() && m_controller
                              && m_controller->contains(m_editingId);
    m_deleteButton->setEnabled(hasSelection);
}

void SendTargetsDialog::showError(const QString &title, const QString &error)
{
    QMessageBox::warning(this, title, error.isEmpty() ? tr("操作失败") : error);
}

QStringList SendTargetsDialog::formArguments() const
{
    QStringList args;
    const QStringList lines = m_argsEdit->toPlainText().split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            args.append(trimmed);
        }
    }
    return args;
}

void SendTargetsDialog::onSelectionChanged()
{
    if (!m_controller) {
        return;
    }
    const QListWidgetItem *item = m_list->currentItem();
    if (!item || !item->flags().testFlag(Qt::ItemIsEnabled)) {
        return;
    }
    const domain::SendToTarget target =
        m_controller->targetFor(item->data(Qt::UserRole).toString());
    if (!target.isValid()) {
        return;
    }
    m_editingId = target.id;
    fillForm(target);
    updateButtons();
}

void SendTargetsDialog::onNew()
{
    {
        const QSignalBlocker blocker(m_list);
        m_list->setCurrentRow(-1);
    }
    m_editingId.clear();
    clearForm();
    updateButtons();
    m_nameEdit->setFocus();
}

void SendTargetsDialog::onBrowse()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("选择程序"),
                                                      m_commandEdit->text().trimmed());
    if (!path.isEmpty()) {
        m_commandEdit->setText(path);
    }
}

void SendTargetsDialog::onSave()
{
    if (!m_controller) {
        return;
    }
    domain::SendToTarget target;
    target.id = m_editingId;
    target.name = m_nameEdit->text().trimmed();
    target.command = m_commandEdit->text().trimmed();
    target.arguments = formArguments();

    QString error;
    if (m_editingId.isEmpty()) {
        const QString newId = m_controller->addTarget(target, &error);
        if (newId.isEmpty()) {
            showError(tr("添加发送目标失败"), error);
            return;
        }
        m_editingId = newId;
        reload();
        selectId(newId);
    } else {
        if (!m_controller->updateTarget(target, &error)) {
            showError(tr("保存发送目标失败"), error);
            return;
        }
        reload();
        selectId(m_editingId);
    }
}

void SendTargetsDialog::onDelete()
{
    if (!m_controller || m_editingId.isEmpty()) {
        return;
    }
    const domain::SendToTarget target = m_controller->targetFor(m_editingId);
    if (!target.isValid()) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("删除发送目标"), tr("确定删除发送目标「%1」吗？").arg(target.name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->removeTarget(m_editingId, &error)) {
        showError(tr("删除发送目标失败"), error);
        return;
    }
    m_editingId.clear();
    {
        const QSignalBlocker blocker(m_list);
        m_list->setCurrentRow(-1);
    }
    clearForm();
    reload();
}

} // namespace ui
} // namespace miaolan
