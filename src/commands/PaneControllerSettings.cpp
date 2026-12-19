#include "commands/PaneController.h"

#include "domain/SearchModels.h"

namespace miaolan {
namespace commands {

void PaneController::setViewMode(domain::ViewMode mode)
{
    if (currentTab().viewMode == mode) {
        return;
    }
    activeTabState().viewMode = mode;
    emit viewStateChanged();
}

void PaneController::setSortField(domain::SortField field)
{
    domain::TabState &tab = activeTabState();
    if (tab.sortField == field) {
        tab.sortOrder = tab.sortOrder == domain::SortOrder::Ascending
                            ? domain::SortOrder::Descending
                            : domain::SortOrder::Ascending;
    } else {
        tab.sortField = field;
        tab.sortOrder = domain::SortOrder::Ascending;
    }
    emit viewStateChanged();
    scheduleOrder();
}

void PaneController::setSortOrder(domain::SortOrder order)
{
    if (currentTab().sortOrder == order) {
        return;
    }
    activeTabState().sortOrder = order;
    emit viewStateChanged();
    scheduleOrder();
}

void PaneController::setGroupBy(domain::GroupBy groupBy)
{
    if (currentTab().groupBy == groupBy) {
        return;
    }
    activeTabState().groupBy = groupBy;
    emit viewStateChanged();
    scheduleOrder();
}

void PaneController::setShowHidden(bool show)
{
    if (currentTab().showHidden == show) {
        return;
    }
    activeTabState().showHidden = show;
    emit viewStateChanged();
    scheduleOrder();
}

void PaneController::setQuickFilter(const QString &text)
{
    if (currentTab().quickFilter == text) {
        return;
    }
    activeTabState().quickFilter = text;
    emit viewStateChanged();
    scheduleOrder();
}

void PaneController::setTypeFilter(const QString &category)
{
    const QString normalized =
        domain::isValidTypeCategory(category) ? category : QString();
    if (currentTab().typeFilter == normalized) {
        return;
    }
    activeTabState().typeFilter = normalized;
    emit viewStateChanged();
    scheduleOrder();
}

void PaneController::setTreeVisible(bool visible)
{
    if (m_state.treeVisible == visible) {
        return;
    }
    m_state.treeVisible = visible;
    emit viewStateChanged();
}

void PaneController::setColumnWidth(int column, int width)
{
    domain::TabState &tab = activeTabState();
    if (column < 0 || column >= domain::kColumnCount || width <= 0) {
        return;
    }
    if (tab.columnWidths.at(column) == width) {
        return;
    }
    tab.columnWidths[column] = width;
    emit viewStateChanged();
}

void PaneController::setColumnHidden(int column, bool hidden)
{
    domain::TabState &tab = activeTabState();
    if (column < 0 || column >= domain::kColumnCount) {
        return;
    }
    const bool currentlyHidden = tab.hiddenColumns.contains(column);
    if (currentlyHidden == hidden) {
        return;
    }
    if (hidden) {
        tab.hiddenColumns.append(column);
    } else {
        tab.hiddenColumns.removeAll(column);
    }
    emit viewStateChanged();
}

void PaneController::setColumnOrder(const QVector<int> &order)
{
    if (order.size() != domain::kColumnCount) {
        return;
    }
    QVector<bool> seen(domain::kColumnCount, false);
    for (int column : order) {
        if (column < 0 || column >= domain::kColumnCount || seen[column]) {
            return;
        }
        seen[column] = true;
    }
    domain::TabState &tab = activeTabState();
    if (tab.columnOrder == order) {
        return;
    }
    tab.columnOrder = order;
    emit viewStateChanged();
}

} // namespace commands
} // namespace miaolan
