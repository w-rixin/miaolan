#include "ui/dialogs/TaskQueueDialog.h"

#include "commands/FileActions.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

TaskQueueDialog::TaskQueueDialog(commands::FileActions *actions, QWidget *parent)
    : QDialog(parent), m_actions(actions)
{
    setWindowTitle(tr("任务队列"));
    setModal(false);
    resize(640, 360);

    auto *layout = new QVBoxLayout(this);
    auto *hint = new QLabel(tr("正在执行与排队等待中的文件操作任务。选中任务后可暂停/继续或取消。"), this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(2);
    m_table->setHorizontalHeaderLabels(QStringList{tr("任务"), tr("状态")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    layout->addWidget(m_table, 1);

    m_emptyLabel = new QLabel(tr("当前没有正在执行或排队的文件操作任务。"), this);
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setEnabled(false);
    layout->addWidget(m_emptyLabel, 1);

    auto *buttons = new QHBoxLayout();
    m_pauseButton = new QPushButton(tr("暂停"), this);
    m_cancelButton = new QPushButton(tr("取消所选"), this);
    m_cancelAllButton = new QPushButton(tr("全部取消"), this);
    buttons->addWidget(m_pauseButton);
    buttons->addWidget(m_cancelButton);
    buttons->addWidget(m_cancelAllButton);
    buttons->addStretch(1);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    closeButton->setDefault(true);
    buttons->addWidget(closeButton);
    layout->addLayout(buttons);

    connect(m_table, &QTableWidget::itemSelectionChanged, this, &TaskQueueDialog::updateButtons);
    connect(m_pauseButton, &QPushButton::clicked, this, &TaskQueueDialog::onPauseResume);
    connect(m_cancelButton, &QPushButton::clicked, this, &TaskQueueDialog::onCancelSelected);
    connect(m_cancelAllButton, &QPushButton::clicked, this, &TaskQueueDialog::onCancelAll);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::close);

    if (m_actions) {
        connect(m_actions, &commands::FileActions::taskStarted, this, &TaskQueueDialog::refresh);
        connect(m_actions, &commands::FileActions::taskFinished, this, &TaskQueueDialog::refresh);
        connect(m_actions, &commands::FileActions::pausedChanged, this, &TaskQueueDialog::refresh);
        connect(m_actions, &commands::FileActions::queueChanged, this, &TaskQueueDialog::refresh);
        connect(m_actions, &commands::FileActions::progressChanged, this,
                &TaskQueueDialog::onProgress);
    }
    refresh();
}

quint64 TaskQueueDialog::selectedTaskId() const
{
    if (!m_table) {
        return 0;
    }
    const int row = m_table->currentRow();
    if (row < 0 || row >= m_items.size()) {
        return 0;
    }
    const QTableWidgetItem *item = m_table->item(row, 0);
    return item ? item->data(Qt::UserRole).toULongLong() : 0;
}

int TaskQueueDialog::rowForTask(quint64 taskId) const
{
    for (int row = 0; row < m_items.size(); ++row) {
        if (m_items.at(row).id == taskId) {
            return row;
        }
    }
    return -1;
}

QString TaskQueueDialog::statusText(const domain::OperationTaskInfo &info) const
{
    if (!info.active) {
        return tr("等待中");
    }
    if (info.paused) {
        return tr("已暂停");
    }
    if (m_progressTaskId == info.id && m_progressTotal > 0) {
        const int percent =
            qBound(0, static_cast<int>(m_progressDone * 100 / m_progressTotal), 100);
        return tr("进行中 %1%").arg(percent);
    }
    return tr("进行中");
}

void TaskQueueDialog::refresh()
{
    const quint64 previous = selectedTaskId();
    m_items = m_actions ? m_actions->taskQueue() : QList<domain::OperationTaskInfo>();

    bool activePresent = false;
    for (const domain::OperationTaskInfo &info : m_items) {
        if (info.active && info.id == m_progressTaskId) {
            activePresent = true;
        }
    }
    if (!activePresent) {
        m_progressTaskId = 0;
        m_progressDone = 0;
        m_progressTotal = 0;
    }

    const bool empty = m_items.isEmpty();
    m_table->setVisible(!empty);
    m_emptyLabel->setVisible(empty);
    {
        const QSignalBlocker blocker(m_table);
        m_table->clearContents();
        m_table->setRowCount(m_items.size());
        for (int row = 0; row < m_items.size(); ++row) {
            const domain::OperationTaskInfo &info = m_items.at(row);
            auto *nameItem = new QTableWidgetItem(info.description);
            nameItem->setData(Qt::UserRole, info.id);
            nameItem->setToolTip(info.description);
            m_table->setItem(row, 0, nameItem);
            auto *statusItem = new QTableWidgetItem(statusText(info));
            statusItem->setTextAlignment(Qt::AlignCenter);
            m_table->setItem(row, 1, statusItem);
            if (info.id == previous) {
                m_table->selectRow(row);
            }
        }
    }
    updateButtons();
}

void TaskQueueDialog::onProgress(quint64 taskId, qint64 doneBytes, qint64 totalBytes,
                                 const QString &currentFile)
{
    Q_UNUSED(currentFile);
    if (taskId == 0) {
        return;
    }
    m_progressTaskId = taskId;
    m_progressDone = doneBytes;
    m_progressTotal = totalBytes;
    const int row = rowForTask(taskId);
    if (row < 0 || !m_items.at(row).active) {
        return;
    }
    if (QTableWidgetItem *statusItem = m_table->item(row, 1)) {
        statusItem->setText(statusText(m_items.at(row)));
    }
}

void TaskQueueDialog::updateButtons()
{
    const quint64 id = selectedTaskId();
    const int row = rowForTask(id);
    const bool hasSelection = row >= 0;
    const bool activeSelected = hasSelection && m_items.at(row).active;

    m_pauseButton->setEnabled(activeSelected);
    m_pauseButton->setText(activeSelected && m_items.at(row).paused ? tr("继续") : tr("暂停"));
    m_cancelButton->setEnabled(hasSelection);
    m_cancelAllButton->setEnabled(!m_items.isEmpty());
}

void TaskQueueDialog::onPauseResume()
{
    if (!m_actions) {
        return;
    }
    const quint64 id = selectedTaskId();
    const int row = rowForTask(id);
    if (row < 0 || !m_items.at(row).active) {
        return;
    }
    if (m_items.at(row).paused) {
        m_actions->resumeTask(id);
    } else {
        m_actions->pauseTask(id);
    }
}

void TaskQueueDialog::onCancelSelected()
{
    if (!m_actions) {
        return;
    }
    const quint64 id = selectedTaskId();
    if (id != 0) {
        m_actions->cancelTask(id);
    }
}

void TaskQueueDialog::onCancelAll()
{
    if (!m_actions || m_items.isEmpty()) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("全部取消"), tr("确定取消全部 %1 个任务吗？").arg(m_items.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    const QList<domain::OperationTaskInfo> snapshot = m_items;
    for (const domain::OperationTaskInfo &info : snapshot) {
        m_actions->cancelTask(info.id);
    }
}

} // namespace ui
} // namespace miaolan
