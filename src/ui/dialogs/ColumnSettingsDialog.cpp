#include "ui/dialogs/ColumnSettingsDialog.h"

#include "commands/PaneController.h"
#include "domain/TabState.h"
#include "domain/ViewTypes.h"

#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QtGlobal>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

ColumnSettingsDialog::ColumnSettingsDialog(commands::PaneController *controller, QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("列设置"));
    setModal(true);
    resize(360, 340);

    m_order = controller ? controller->currentTab().columnOrder : QVector<int>();
    if (m_order.size() != domain::kColumnCount) {
        m_order.clear();
        for (int i = 0; i < domain::kColumnCount; ++i) {
            m_order.append(i);
        }
    }

    auto *root = new QVBoxLayout(this);
    root->addWidget(new QLabel(tr("调整列顺序（上移/下移），勾选决定是否显示："), this));

    m_list = new QListWidget(this);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    root->addWidget(m_list, 1);

    auto *buttonRow = new QHBoxLayout;
    auto *upButton = new QPushButton(tr("上移"), this);
    auto *downButton = new QPushButton(tr("下移"), this);
    buttonRow->addWidget(upButton);
    buttonRow->addWidget(downButton);
    buttonRow->addStretch(1);
    root->addLayout(buttonRow);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         Qt::Horizontal, this);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &ColumnSettingsDialog::apply);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(upButton, &QPushButton::clicked, this, &ColumnSettingsDialog::moveUp);
    connect(downButton, &QPushButton::clicked, this, &ColumnSettingsDialog::moveDown);

    rebuildList();
}

QString ColumnSettingsDialog::columnTitle(int column)
{
    switch (static_cast<domain::Column>(column)) {
    case domain::Column::Name:
        return tr("名称");
    case domain::Column::Size:
        return tr("大小");
    case domain::Column::Type:
        return tr("类型");
    case domain::Column::Modified:
        return tr("修改时间");
    }
    return QString();
}

void ColumnSettingsDialog::rebuildList()
{
    const int current = m_list->currentRow();
    m_list->clear();
    const QVector<int> hidden = controllerHiddenColumns();
    for (int column : m_order) {
        auto *item = new QListWidgetItem(columnTitle(column), m_list);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(hidden.contains(column) ? Qt::Unchecked : Qt::Checked);
        item->setData(Qt::UserRole, column);
    }
    if (current >= 0 && current < m_list->count()) {
        m_list->setCurrentRow(current);
    } else if (m_list->count() > 0) {
        m_list->setCurrentRow(0);
    }
}

QVector<int> ColumnSettingsDialog::controllerHiddenColumns() const
{
    if (!m_controller) {
        return QVector<int>();
    }
    return m_controller->currentTab().hiddenColumns;
}

void ColumnSettingsDialog::moveUp()
{
    const int row = m_list->currentRow();
    if (row <= 0) {
        return;
    }
    qSwap(m_order[row], m_order[row - 1]);
    rebuildList();
    m_list->setCurrentRow(row - 1);
}

void ColumnSettingsDialog::moveDown()
{
    const int row = m_list->currentRow();
    if (row < 0 || row >= m_order.size() - 1) {
        return;
    }
    qSwap(m_order[row], m_order[row + 1]);
    rebuildList();
    m_list->setCurrentRow(row + 1);
}

void ColumnSettingsDialog::apply()
{
    if (m_controller) {
        m_controller->setColumnOrder(m_order);
        const QVector<int> previousHidden = m_controller->currentTab().hiddenColumns;
        for (int row = 0; row < m_list->count(); ++row) {
            const int column = m_list->item(row)->data(Qt::UserRole).toInt();
            const bool visible = m_list->item(row)->checkState() == Qt::Checked;
            const bool currentlyHidden = previousHidden.contains(column);
            if (currentlyHidden == visible) {
                m_controller->setColumnHidden(column, !visible);
            }
        }
    }
    accept();
}

} // namespace ui
} // namespace miaolan
