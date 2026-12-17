#include "ui/dialogs/OperationHistoryDialog.h"

#include "commands/FileActions.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

OperationHistoryDialog::OperationHistoryDialog(commands::FileActions *actions, QWidget *parent)
    : QDialog(parent), m_actions(actions)
{
    setWindowTitle(tr("操作历史"));
    setModal(false);
    resize(720, 400);

    auto *layout = new QVBoxLayout(this);
    auto *hint = new QLabel(tr("最近的文件操作记录。失败或取消的任务可重试；撤销操作不重试。"), this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels(
        QStringList{tr("时间"), tr("操作"), tr("结果"), tr("说明")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(m_table, 1);

    m_emptyLabel = new QLabel(tr("暂无操作历史。"), this);
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setEnabled(false);
    layout->addWidget(m_emptyLabel, 1);

    auto *buttons = new QHBoxLayout();
    m_retryButton = new QPushButton(tr("重试所选"), this);
    m_clearButton = new QPushButton(tr("清空记录"), this);
    buttons->addWidget(m_retryButton);
    buttons->addWidget(m_clearButton);
    buttons->addStretch(1);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    closeButton->setDefault(true);
    buttons->addWidget(closeButton);
    layout->addLayout(buttons);

    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]() {
        m_retryButton->setEnabled(selectedIndex() >= 0);
    });
    connect(m_retryButton, &QPushButton::clicked, this, &OperationHistoryDialog::retrySelected);
    connect(m_clearButton, &QPushButton::clicked, this, &OperationHistoryDialog::clearAll);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::close);

    if (m_actions) {
        connect(m_actions, &commands::FileActions::historyChanged, this,
                &OperationHistoryDialog::refresh);
    }
    refresh();
}

int OperationHistoryDialog::selectedIndex() const
{
    return m_table ? m_table->currentRow() : -1;
}

void OperationHistoryDialog::refresh()
{
    m_items = m_actions ? m_actions->operationHistory() : QList<domain::OperationRecord>();
    const bool empty = m_items.isEmpty();
    m_table->setVisible(!empty);
    m_emptyLabel->setVisible(empty);
    m_clearButton->setEnabled(!empty);
    {
        const QSignalBlocker blocker(m_table);
        m_table->clearContents();
        m_table->setRowCount(m_items.size());
        for (int row = 0; row < m_items.size(); ++row) {
            const domain::OperationRecord &record = m_items.at(row);
            QString result;
            if (record.cancelled) {
                result = tr("已取消");
            } else if (record.success) {
                result = tr("成功");
            } else {
                result = tr("失败");
            }
            const QString detail = record.error.isEmpty() ? record.description : record.error;
            m_table->setItem(row, 0, new QTableWidgetItem(record.time));
            m_table->setItem(row, 1, new QTableWidgetItem(record.description));
            auto *resultItem = new QTableWidgetItem(result);
            resultItem->setTextAlignment(Qt::AlignCenter);
            m_table->setItem(row, 2, resultItem);
            m_table->setItem(row, 3, new QTableWidgetItem(detail));
        }
    }
    m_retryButton->setEnabled(selectedIndex() >= 0);
}

void OperationHistoryDialog::retrySelected()
{
    if (!m_actions) {
        return;
    }
    const int row = selectedIndex();
    if (row < 0 || row >= m_items.size()) {
        return;
    }
    if (m_actions->retryOperation(row) == 0) {
        QMessageBox::information(this, tr("重试"), tr("该记录不支持重试（撤销操作或原始参数已失效）。"));
    }
}

void OperationHistoryDialog::clearAll()
{
    if (!m_actions) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("清空记录"), tr("确定清空全部操作历史吗？此操作不影响已撤销栈。"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        m_actions->clearOperationHistory();
    }
}

} // namespace ui
} // namespace miaolan
