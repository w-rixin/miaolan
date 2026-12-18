#include "ui/pane/PaneWidget.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/RemoteController.h"
#include "commands/WorkspaceController.h"
#include "domain/FileEntry.h"
#include "domain/RemoteModels.h"
#include "domain/TabState.h"
#include "infra/FormatUtils.h"
#include "infra/PathUtils.h"
#include "ui/fileview/FileListModel.h"
#include "ui/fileview/FileView.h"
#include "ui/pane/AddressBar.h"
#include "ui/pane/PaneTabBar.h"

#include <QComboBox>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QSet>
#include <QSignalBlocker>
#include <QStyle>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>

namespace miaolan {
namespace ui {

commands::PaneController *PaneWidget::controller() const
{
    return m_workspace ? m_workspace->pane(m_paneIndex) : nullptr;
}

void PaneWidget::setActive(bool active)
{
    if (m_active == active) {
        return;
    }
    m_active = active;
    setProperty("active", active);
    style()->unpolish(this);
    style()->polish(this);
    update();
}

void PaneWidget::refreshTabs()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    const domain::PaneState &state = ctrl->state();
    QSignalBlocker blocker(m_tabBar);
    while (m_tabBar->count() > 0) {
        m_tabBar->removeTab(0);
    }
    for (const domain::TabState &tab : state.tabs) {
        QString title = path::displayName(tab.path);
        QString connectionId;
        QString remotePath;
        if (domain::parseRemoteTabPath(tab.path, &connectionId, &remotePath)) {
            QString connectionName = connectionId;
            if (commands::RemoteController *remote =
                    m_workspace ? m_workspace->remoteController() : nullptr) {
                if (const domain::RemoteConnection *connection =
                        remote->findConnection(connectionId)) {
                    connectionName = connection->name;
                }
            }
            const QString leaf = remotePath == QStringLiteral("/")
                                     ? QStringLiteral("/")
                                     : path::displayName(remotePath);
            title = QStringLiteral("%1 · %2").arg(connectionName, leaf);
        }
        const int index = m_tabBar->addTab(title);
        m_tabBar->setTabToolTip(index, tab.path);
    }
    m_tabBar->setCurrentIndex(state.activeTab);
    m_tabBar->setTabsClosable(state.tabs.size() > 1);
    m_tabBar->updateAddButtonPosition();
}

void PaneWidget::refreshCurrentTab()
{
    if (m_filterTimer) {
        m_filterTimer->stop();
    }
    refreshTabs();
    refreshAddress();
    refreshViewState();
    refreshView();
}

void PaneWidget::refreshAddress()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    const domain::TabState &tab = ctrl->currentTab();
    const bool remote = ctrl->isRemoteTab();
    m_addressBar->setPath(tab.path);
    m_addressBar->setFavorite(!remote && m_workspace->isFavorite(tab.path));
    m_addressBar->setFavoriteVisible(!remote);
    // 地址栏补全候选：最近访问的路径 + 当前目录直接子目录。
    {
        QStringList candidates = m_workspace->recentPaths();
        if (!remote && tab.path.startsWith(QLatin1Char('/'))) {
            const QStringList subDirs = m_workspace->subdirectories(tab.path, 100);
            for (const QString &name : subDirs) {
                candidates.append(path::child(tab.path, name));
            }
        }
        m_addressBar->setCompletionPaths(candidates);
    }
    if (!remote && tab.path.startsWith(QLatin1Char('/'))
        && !commands::FileActions::isArchivePseudoPath(tab.path)) {
        m_workspace->noteVisitedPath(tab.path);
    }
    refreshHistoryState();
}

void PaneWidget::refreshHistoryState()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    const domain::TabState &tab = ctrl->currentTab();
    m_addressBar->setNavigationState(ctrl->canGoBack(), ctrl->canGoForward(), ctrl->canGoUp());
    m_addressBar->setHistoryPaths(tab.backStack, tab.forwardStack);
}

void PaneWidget::refreshView()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    const domain::TabState &tab = ctrl->currentTab();
    const bool iconMode = tab.viewMode == domain::ViewMode::Icons;
    m_fileView->setViewMode(tab.viewMode);
    m_fileView->setDirectoryPath(tab.path);
    m_syncingSelection = true;
    m_fileView->model()->setContent(ctrl->entries(), ctrl->viewOrder(), iconMode);
    m_syncingSelection = false;
    syncSelectionFromController();
    refreshStatus();
}

void PaneWidget::refreshViewState()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    const domain::TabState &tab = ctrl->currentTab();
    m_fileView->setViewMode(tab.viewMode); // 模式须随 viewStateChanged 即时生效
    const bool transferMode = tab.viewMode == domain::ViewMode::Transfer;
    if (m_tabBar) m_tabBar->setVisible(!transferMode);       // 传输视图隐藏标签栏
    if (m_tabSeparator) m_tabSeparator->setVisible(!transferMode);
    m_fileView->setSortState(tab.sortField, tab.sortOrder);
    m_fileView->applyColumnLayout(tab.columnWidths, tab.hiddenColumns);

    {
        QSignalBlocker blocker(m_groupCombo);
        const int index = m_groupCombo->findData(static_cast<int>(tab.groupBy));
        m_groupCombo->setCurrentIndex(index >= 0 ? index : 0);
    }
    {
        QSignalBlocker blockerDetails(m_detailsButton);
        QSignalBlocker blockerIcons(m_iconsButton);
        QSignalBlocker blockerColumns(m_columnsButton);
        QSignalBlocker blockerTransfer(m_transferButton);
        m_detailsButton->setChecked(tab.viewMode == domain::ViewMode::Details);
        m_iconsButton->setChecked(tab.viewMode == domain::ViewMode::Icons);
        m_columnsButton->setChecked(tab.viewMode == domain::ViewMode::Columns);
        m_transferButton->setChecked(tab.viewMode == domain::ViewMode::Transfer);
    }
    if (m_filterEdit->text() != tab.quickFilter && !m_filterTimer->isActive()) {
        QSignalBlocker blocker(m_filterEdit);
        m_filterEdit->setText(tab.quickFilter);
    }
    {
        QSignalBlocker blocker(m_typeCombo);
        const int index = m_typeCombo->findData(tab.typeFilter);
        m_typeCombo->setCurrentIndex(index >= 0 ? index : 0);
    }
}

void PaneWidget::refreshStatus()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    QString text;
    if (!ctrl->loadError().isEmpty()) {
        text = ctrl->loadError();
    } else if (ctrl->isLoading()) {
        text = tr("正在加载…");
    } else {
        const int total = ctrl->entries().size();
        const int shown = ctrl->viewOrder().order.size();
        const int selected = ctrl->selectedCount();
        if (shown != total) {
            text = tr("显示 %1 / 共 %2 项，已选 %3 项").arg(shown).arg(total).arg(selected);
        } else {
            text = tr("共 %1 项，已选 %2 项").arg(total).arg(selected);
        }
        // 已选文件的大小合计（文件夹不计入）。
        if (selected > 0) {
            QSet<QString> selectedSet;
            const QStringList &selectedNames = ctrl->selectedNames();
            for (const QString &name : selectedNames) {
                selectedSet.insert(name);
            }
            qint64 bytes = 0;
            bool hasSize = false;
            const QList<domain::FileEntry> &entries = ctrl->entries();
            for (const domain::FileEntry &entry : entries) {
                if (!selectedSet.contains(entry.name)) {
                    continue;
                }
                if (!entry.isDir) {
                    bytes += entry.size;
                    hasSize = true;
                } else {
                    const qint64 dirSize = ctrl->cachedFolderSize(entry.name);
                    if (dirSize >= 0) {
                        bytes += dirSize;
                        hasSize = true;
                    }
                }
            }
            if (hasSize) {
                text += tr("（%1）").arg(infra::formatByteSize(bytes));
            }
        }
    }
    if (ctrl->isRemoteTab()) {
        text = tr("远程 · %1").arg(text);
    }
    const qint64 available = ctrl->availableBytes();
    if (available >= 0) {
        text += tr("  ·  可用 %1").arg(infra::formatByteSize(available));
    }
    m_statusLabel->setText(text);
}

void PaneWidget::onFilterTimeout()
{
    commands::PaneController *ctrl = controller();
    if (ctrl) {
        ctrl->setQuickFilter(m_filterEdit->text());
    }
}

void PaneWidget::onEntryActivated(int entryIndex)
{
    commands::PaneController *ctrl = controller();
    if (!ctrl || entryIndex < 0 || entryIndex >= ctrl->entries().size()) {
        return;
    }
    const domain::FileEntry &entry = ctrl->entries().at(entryIndex);
    if (ctrl->isRemoteTab()) {
        activateRemoteEntry(entry);
        return;
    }
    const QString fullPath = path::child(ctrl->currentTab().path, entry.name);
    if (entry.isDir || commands::FileActions::isArchiveFilePath(fullPath)) {
        // 目录进入；本地压缩包进入内置只读浏览（伪路径）。
        ctrl->openPath(fullPath);
    } else {
        QString error;
        if (!m_workspace->fileActions()->openPath(fullPath, &error) && !error.isEmpty()) {
            QMessageBox::warning(this, tr("打开失败"), error);
        }
    }
}

void PaneWidget::onTreePathActivated(const QString &path)
{
    commands::PaneController *ctrl = controller();
    if (ctrl) {
        ctrl->openPath(path);
    }
}

} // namespace ui
} // namespace miaolan
