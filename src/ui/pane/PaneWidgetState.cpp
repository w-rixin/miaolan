#include "ui/pane/PaneWidget.h"

#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/FileEntry.h"
#include "domain/TabState.h"
#include "infra/PathUtils.h"
#include "ui/fileview/FileListModel.h"
#include "ui/fileview/FileView.h"
#include "ui/pane/AddressBar.h"
#include "ui/tree/FolderTreeWidget.h"

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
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
        const int index = m_tabBar->addTab(path::displayName(tab.path));
        m_tabBar->setTabToolTip(index, tab.path);
    }
    m_tabBar->setCurrentIndex(state.activeTab);
    m_tabBar->setTabsClosable(state.tabs.size() > 1);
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
    m_addressBar->setPath(tab.path);
    m_addressBar->setFavorite(m_workspace->isFavorite(tab.path));
    refreshHistoryState();
}

void PaneWidget::refreshHistoryState()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    m_addressBar->setNavigationState(ctrl->canGoBack(), ctrl->canGoForward(), ctrl->canGoUp());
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
    m_fileView->model()->setContent(ctrl->entries(), ctrl->viewOrder(), iconMode);
    refreshStatus();
}

void PaneWidget::refreshViewState()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    const domain::TabState &tab = ctrl->currentTab();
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
        m_detailsButton->setChecked(tab.viewMode == domain::ViewMode::Details);
        m_iconsButton->setChecked(tab.viewMode == domain::ViewMode::Icons);
    }
    {
        QSignalBlocker blocker(m_treeButton);
        m_treeButton->setChecked(ctrl->state().treeVisible);
    }
    m_tree->setVisible(ctrl->state().treeVisible);

    if (m_filterEdit->text() != tab.quickFilter && !m_filterTimer->isActive()) {
        QSignalBlocker blocker(m_filterEdit);
        m_filterEdit->setText(tab.quickFilter);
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
        const int selected = m_fileView->selectedEntryCount();
        if (shown != total) {
            text = tr("显示 %1 / 共 %2 项，已选 %3 项").arg(shown).arg(total).arg(selected);
        } else {
            text = tr("共 %1 项，已选 %2 项").arg(total).arg(selected);
        }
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
    if (entry.isDir) {
        ctrl->openPath(path::child(ctrl->currentTab().path, entry.name));
    } else {
        m_statusLabel->setText(tr("打开文件在 M2 接入：%1").arg(entry.name));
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
