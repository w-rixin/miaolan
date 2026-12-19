#include "ui/dialogs/TrashDialog.h"

#include "commands/TrashController.h"

#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

TrashDialog::TrashDialog(commands::TrashController *controller, QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("回收站"));
    setModal(true);
    resize(820, 500);

    auto *root = new QVBoxLayout(this);
    m_summary = new QLabel(this);
    m_summary->setWordWrap(true);
    root->addWidget(m_summary);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels(QStringList() << tr("名称") << tr("原位置")
                                                     << tr("删除时间"));
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->verticalHeader()->setVisible(false);
    root->addWidget(m_table, 1);

    auto *buttonRow = new QHBoxLayout;
    m_restoreButton = new QPushButton(tr("还原所选"), this);
    m_deleteButton = new QPushButton(tr("永久删除"), this);
    m_emptyButton = new QPushButton(tr("清空回收站"), this);
    buttonRow->addWidget(m_restoreButton);
    buttonRow->addWidget(m_deleteButton);
    buttonRow->addWidget(m_emptyButton);
    buttonRow->addStretch(1);
    root->addLayout(buttonRow);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, Qt::Horizontal, this);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(m_restoreButton, &QPushButton::clicked, this, &TrashDialog::restoreSelected);
    connect(m_deleteButton, &QPushButton::clicked, this, &TrashDialog::deleteSelected);
    connect(m_emptyButton, &QPushButton::clicked, this, &TrashDialog::emptyAll);

    refresh();
}

QString TrashDialog::selectedInfoPath() const
{
    const int row = m_table->currentRow();
    if (row < 0 || row >= m_entries.size()) {
        return QString();
    }
    return m_entries.at(row).infoPath;
}

void TrashDialog::refresh()
{
    m_entries = m_controller ? m_controller->list() : QVector<domain::TrashEntry>();
    m_table->setRowCount(m_entries.size());
    for (int row = 0; row < m_entries.size(); ++row) {
        const domain::TrashEntry &entry = m_entries.at(row);
        m_table->setItem(row, 0, new QTableWidgetItem(entry.name));
        m_table->setItem(row, 1, new QTableWidgetItem(entry.originalPath));
        m_table->setItem(row, 2, new QTableWidgetItem(entry.deletionDate));
    }
    const bool hasAny = !m_entries.isEmpty();
    m_restoreButton->setEnabled(hasAny);
    m_deleteButton->setEnabled(hasAny);
    m_emptyButton->setEnabled(hasAny);
    m_summary->setText(tr("回收站中共有 %1 个项目。").arg(m_entries.size()));
    if (hasAny) {
        m_table->setCurrentCell(0, 0);
    }
}

void TrashDialog::restoreSelected()
{
    const QString infoPath = selectedInfoPath();
    if (infoPath.isEmpty() || !m_controller) {
        return;
    }
    QString error;
    if (m_controller->restore(infoPath, &error)) {
        refresh();
    } else {
        QMessageBox::warning(this, tr("还原失败"),
                             error.isEmpty() ? tr("无法还原该项目") : error);
    }
}

void TrashDialog::deleteSelected()
{
    const QString infoPath = selectedInfoPath();
    if (infoPath.isEmpty() || !m_controller) {
        return;
    }
    if (QMessageBox::question(this, tr("永久删除"),
                              tr("永久删除后无法恢复，确定继续？"),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (m_controller->permanentDelete(infoPath, &error)) {
        refresh();
    } else {
        QMessageBox::warning(this, tr("删除失败"),
                             error.isEmpty() ? tr("无法永久删除该项目") : error);
    }
}

void TrashDialog::emptyAll()
{
    if (!m_controller || m_entries.isEmpty()) {
        return;
    }
    if (QMessageBox::question(this, tr("清空回收站"),
                              tr("将永久删除回收站中的全部项目，无法恢复，确定继续？"),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    QString error;
    const int removed = m_controller->empty(&error);
    refresh();
    if (!error.isEmpty()) {
        QMessageBox::warning(this, tr("清空回收站"), error);
    } else {
        QMessageBox::information(this, tr("清空回收站"), tr("已永久删除 %1 个项目。").arg(removed));
    }
}

} // namespace ui
} // namespace miaolan
