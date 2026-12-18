#include "ui/lan/LanPane.h"

#include "commands/FileActions.h"
#include "commands/LanController.h"
#include "domain/LanModels.h"
#include "infra/PathUtils.h"
#include "ui/lan/LanInboxList.h"

#include <QAction>
#include <QDesktopServices>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QUrl>
#include <QWidget>

namespace miaolan {
namespace ui {

domain::LanTransfer LanPane::selectedTransfer() const
{
    domain::LanTransfer result;
    if (!m_controller) {
        return result;
    }
    // 从当前有选中项的列表读取（发送/接收两个列表共用右键菜单）。
    QListWidgetItem *item = nullptr;
    if (m_incomingList && m_incomingList->currentItem()) {
        item = m_incomingList->currentItem();
    } else if (m_outgoingList && m_outgoingList->currentItem()) {
        item = m_outgoingList->currentItem();
    }
    if (!item) {
        return result;
    }
    const quint64 id = item->data(Qt::UserRole).toULongLong();
    const QVector<domain::LanTransfer> tasks = m_controller->tasks();
    for (const domain::LanTransfer &task : tasks) {
        if (task.id == id) {
            return task;
        }
    }
    return result;
}

// 传输条目右键：失败任务可重试、终止；完成且已落盘的接收项可打开或定位到文件夹。
void LanPane::onTransferContextMenu(const QPoint &pos)
{
    if (!m_controller) {
        return;
    }
    auto *list = qobject_cast<LanInboxList *>(sender());
    if (!list) {
        return;
    }
    QListWidgetItem *item = list->itemAt(pos);
    if (!item) {
        return;
    }
    // 清掉另一列表的选中，保证 selectedTransfer 读到的是本次右键的条目。
    if (m_incomingList && list != m_incomingList) {
        m_incomingList->clearSelection();
    }
    if (m_outgoingList && list != m_outgoingList) {
        m_outgoingList->clearSelection();
    }
    list->setCurrentItem(item);
    const domain::LanTransfer task = selectedTransfer();
    QMenu menu(this);
    if (task.state == domain::LanTransferState::Failed) {
        QAction *retry = menu.addAction(tr("重试"));
        connect(retry, &QAction::triggered, this, [this, task]() {
            QString error;
            if (!m_controller->retryTransfer(task.id, &error)) {
                QMessageBox::warning(this, tr("重试传输"),
                                     error.isEmpty() ? tr("重试失败") : error);
            }
        });
    }
    if (task.state == domain::LanTransferState::Queued
        || task.state == domain::LanTransferState::Transferring) {
        QAction *cancel = menu.addAction(tr("取消传输"));
        connect(cancel, &QAction::triggered, this, [this]() { m_controller->cancelAll(); });
    }
    const bool landed = task.state == domain::LanTransferState::Done
                        && !task.filePath.isEmpty()
                        && commands::FileActions::inspect(task.filePath).exists;
    if (landed) {
        QAction *open = menu.addAction(tr("打开"));
        connect(open, &QAction::triggered, this,
                [task]() { QDesktopServices::openUrl(QUrl::fromLocalFile(task.filePath)); });
        QAction *reveal = menu.addAction(tr("打开所在文件夹"));
        connect(reveal, &QAction::triggered, this, [task]() {
            QDesktopServices::openUrl(QUrl::fromLocalFile(path::parent(task.filePath)));
        });
        menu.addSeparator();
        QAction *hint = menu.addAction(tr("可将此条目拖到另一栏文件视图归档"));
        hint->setEnabled(false);
    }
    if (!menu.isEmpty()) {
        menu.exec(list->viewport()->mapToGlobal(pos));
    }
}

} // namespace ui
} // namespace miaolan
