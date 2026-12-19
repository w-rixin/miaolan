#include "ui/dialogs/ContextMenuDialog.h"

#include "commands/CommandRegistry.h"
#include "commands/ContextMenuController.h"

#include <QDialogButtonBox>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

namespace miaolan {
namespace ui {

ContextMenuDialog::ContextMenuDialog(commands::ContextMenuController *controller, QWidget *parent)
    : QDialog(parent),
      m_controller(controller)
{
    setWindowTitle(tr("自定义右键菜单"));
    resize(460, 520);

    m_list = new QListWidget(this);
    const QStringList enabled = controller ? controller->items() : QStringList();
    commands::CommandRegistry *registry = controller ? controller->registry() : nullptr;
    if (registry) {
        for (const QString &id : registry->commandIds()) {
            const QString title = registry->title(id);
            if (title.isEmpty()) {
                continue;
            }
            auto *item = new QListWidgetItem(QStringLiteral("%1  (%2)").arg(title, id), m_list);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(enabled.contains(id) ? Qt::Checked : Qt::Unchecked);
            item->setData(Qt::UserRole, id);
        }
    }

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *resetButton = buttons->addButton(tr("恢复默认"), QDialogButtonBox::ResetRole);
    buttons->addButton(QDialogButtonBox::Ok);
    buttons->addButton(QDialogButtonBox::Cancel);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_list);
    layout->addWidget(buttons);
    setLayout(layout);

    connect(buttons, &QDialogButtonBox::accepted, this, &ContextMenuDialog::save);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(resetButton, &QPushButton::clicked, this, &ContextMenuDialog::resetDefaults);
}

void ContextMenuDialog::save()
{
    if (!m_controller) {
        reject();
        return;
    }
    QStringList selected;
    for (int i = 0; i < m_list->count(); ++i) {
        const QListWidgetItem *item = m_list->item(i);
        if (item && item->checkState() == Qt::Checked) {
            selected.append(item->data(Qt::UserRole).toString());
        }
    }
    QString error;
    if (!m_controller->setItems(selected, &error)) {
        QMessageBox::warning(this, tr("自定义右键菜单"), error);
        return;
    }
    accept();
}

void ContextMenuDialog::resetDefaults()
{
    m_controller->reset();
    const QStringList enabled = m_controller->items();
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem *item = m_list->item(i);
        if (item) {
            item->setCheckState(enabled.contains(item->data(Qt::UserRole).toString())
                                    ? Qt::Checked
                                    : Qt::Unchecked);
        }
    }
}

} // namespace ui
} // namespace miaolan
