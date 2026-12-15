#include "ui/dialogs/ToolbarSettingsDialog.h"

#include "commands/CommandRegistry.h"
#include "commands/ToolbarController.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

ToolbarSettingsDialog::ToolbarSettingsDialog(commands::ToolbarController *controller,
                                             QWidget *parent)
    : QDialog(parent),
      m_controller(controller)
{
    setWindowTitle(tr("工具栏设置"));
    resize(620, 460);
    auto *layout = new QVBoxLayout(this);

    auto *listsRow = new QHBoxLayout();
    auto *availableColumn = new QVBoxLayout();
    availableColumn->addWidget(new QLabel(tr("可用命令"), this));
    m_availableList = new QListWidget(this);
    availableColumn->addWidget(m_availableList, 1);
    listsRow->addLayout(availableColumn, 1);

    auto *buttonColumn = new QVBoxLayout();
    m_addButton = new QPushButton(tr("添加 →"), this);
    buttonColumn->addWidget(m_addButton);
    m_addSeparatorButton = new QPushButton(tr("添加分隔线"), this);
    buttonColumn->addWidget(m_addSeparatorButton);
    m_removeButton = new QPushButton(tr("← 移除"), this);
    buttonColumn->addWidget(m_removeButton);
    buttonColumn->addSpacing(12);
    m_upButton = new QPushButton(tr("上移"), this);
    buttonColumn->addWidget(m_upButton);
    m_downButton = new QPushButton(tr("下移"), this);
    buttonColumn->addWidget(m_downButton);
    buttonColumn->addStretch(1);
    listsRow->addLayout(buttonColumn);

    auto *toolbarColumn = new QVBoxLayout();
    toolbarColumn->addWidget(new QLabel(tr("工具栏（从上到下显示）"), this));
    m_toolbarList = new QListWidget(this);
    toolbarColumn->addWidget(m_toolbarList, 1);
    listsRow->addLayout(toolbarColumn, 1);
    layout->addLayout(listsRow, 1);

    auto *bottomRow = new QHBoxLayout();
    m_resetButton = new QPushButton(tr("恢复默认"), this);
    bottomRow->addWidget(m_resetButton);
    bottomRow->addStretch(1);
    m_closeButton = new QPushButton(tr("关闭"), this);
    m_closeButton->setDefault(true);
    bottomRow->addWidget(m_closeButton);
    layout->addLayout(bottomRow);

    connect(m_availableList, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *) { onAdd(); });
    connect(m_addButton, &QPushButton::clicked, this, &ToolbarSettingsDialog::onAdd);
    connect(m_addSeparatorButton, &QPushButton::clicked, this,
            &ToolbarSettingsDialog::onAddSeparator);
    connect(m_removeButton, &QPushButton::clicked, this, &ToolbarSettingsDialog::onRemove);
    connect(m_upButton, &QPushButton::clicked, this, &ToolbarSettingsDialog::onMoveUp);
    connect(m_downButton, &QPushButton::clicked, this, &ToolbarSettingsDialog::onMoveDown);
    connect(m_resetButton, &QPushButton::clicked, this, &ToolbarSettingsDialog::onReset);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::accept);

    reloadLists();
}

void ToolbarSettingsDialog::reloadLists()
{
    m_availableList->clear();
    m_toolbarList->clear();
    if (!m_controller || !m_controller->registry()) {
        return;
    }
    commands::CommandRegistry *registry = m_controller->registry();
    const QStringList current = m_controller->items();
    for (const QString &id : registry->commandIds()) {
        if (current.contains(id)) {
            continue;
        }
        auto *item = new QListWidgetItem(registry->title(id), m_availableList);
        item->setData(Qt::UserRole, id);
        item->setToolTip(id);
    }
    for (const QString &id : current) {
        if (id == commands::ToolbarController::separator()) {
            auto *item = new QListWidgetItem(tr("—— 分隔线 ——"), m_toolbarList);
            item->setData(Qt::UserRole, id);
        } else {
            auto *item = new QListWidgetItem(registry->title(id), m_toolbarList);
            item->setData(Qt::UserRole, id);
            item->setToolTip(id);
        }
    }
}

void ToolbarSettingsDialog::selectToolbarRow(int row)
{
    if (row < 0 || row >= m_toolbarList->count()) {
        return;
    }
    m_toolbarList->setCurrentRow(row);
}

void ToolbarSettingsDialog::showError(const QString &error)
{
    QMessageBox::warning(this, tr("工具栏设置失败"),
                         error.isEmpty() ? tr("无法保存工具栏配置") : error);
}

void ToolbarSettingsDialog::onAdd()
{
    if (!m_controller) {
        return;
    }
    const QListWidgetItem *item = m_availableList->currentItem();
    if (!item) {
        return;
    }
    const QString id = item->data(Qt::UserRole).toString();
    QString error;
    if (!m_controller->addItem(id, &error)) {
        showError(error);
        return;
    }
    reloadLists();
    const int row = m_controller->items().indexOf(id);
    selectToolbarRow(row);
}

void ToolbarSettingsDialog::onAddSeparator()
{
    if (!m_controller) {
        return;
    }
    QString error;
    if (!m_controller->addSeparator(&error)) {
        showError(error);
        return;
    }
    reloadLists();
    selectToolbarRow(m_toolbarList->count() - 1);
}

void ToolbarSettingsDialog::onRemove()
{
    if (!m_controller) {
        return;
    }
    const int row = m_toolbarList->currentRow();
    if (row < 0) {
        return;
    }
    QString error;
    if (!m_controller->removeAt(row, &error)) {
        showError(error);
        return;
    }
    reloadLists();
    selectToolbarRow(qMin(row, m_toolbarList->count() - 1));
}

void ToolbarSettingsDialog::onMoveUp()
{
    if (!m_controller) {
        return;
    }
    const int row = m_toolbarList->currentRow();
    if (row <= 0) {
        return;
    }
    QString error;
    if (!m_controller->moveItem(row, -1, &error)) {
        showError(error);
        return;
    }
    reloadLists();
    selectToolbarRow(row - 1);
}

void ToolbarSettingsDialog::onMoveDown()
{
    if (!m_controller) {
        return;
    }
    const int row = m_toolbarList->currentRow();
    if (row < 0 || row >= m_toolbarList->count() - 1) {
        return;
    }
    QString error;
    if (!m_controller->moveItem(row, 1, &error)) {
        showError(error);
        return;
    }
    reloadLists();
    selectToolbarRow(row + 1);
}

void ToolbarSettingsDialog::onReset()
{
    if (!m_controller) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("恢复默认工具栏"), tr("确定将工具栏恢复为默认布局吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->reset(&error)) {
        showError(error);
        return;
    }
    reloadLists();
}

} // namespace ui
} // namespace miaolan
