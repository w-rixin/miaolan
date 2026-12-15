#include "commands/PaneController.h"

#include "domain/NavigationHistory.h"
#include "domain/Selection.h"
#include "infra/PathUtils.h"
#include "infra/Runnable.h"
#include "platform/linux/InotifyWatcher.h"
#include "services/browse/FileViewOrder.h"
#include "services/filesystem/ArchiveNavigator.h"
#include "services/filesystem/DirectoryLoader.h"

#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QThreadPool>

namespace miaolan {
namespace commands {
namespace {

QString normalizePath(const QString &rawPath, const QString &baseDir)
{
    const QString home = QDir::homePath();
    const QString trimmed = rawPath.trimmed();
    if (services::ArchiveNavigator::isArchivePath(trimmed)) {
        QString archiveFile;
        QString inner;
        if (!services::ArchiveNavigator::parsePath(trimmed, &archiveFile, &inner)) {
            return QString();
        }
        return services::ArchiveNavigator::makePath(archiveFile, inner);
    }
    QString cleaned = path::clean(path::expandHome(trimmed, home));
    if (cleaned.isEmpty()) {
        return QString();
    }
    if (!QDir::isAbsolutePath(cleaned)) {
        cleaned = path::clean(path::child(baseDir, cleaned));
    }
    // 本地压缩包文件：进入只读浏览伪路径（列表由 DirectoryLoader 映射包内条目）。
    if (services::ArchiveNavigator::isArchiveFileName(path::displayName(cleaned))) {
        const QFileInfo info(cleaned);
        if (info.exists() && info.isFile()) {
            return services::ArchiveNavigator::makePath(cleaned, QString());
        }
    }
    return cleaned;
}

} // namespace

PaneController::PaneController(services::DirectoryLoader *loader,
                               const domain::PaneState &initial, QObject *parent)
    : QObject(parent),
      m_loader(loader),
      m_state(initial),
      m_alive(std::make_shared<std::atomic_bool>(true))
{
    if (m_state.tabs.isEmpty()) {
        m_state.tabs.append(domain::TabState());
    }
    m_state.activeTab = qBound(0, m_state.activeTab, m_state.tabs.size() - 1);

    setupWatcher();
    if (m_loader) {
        connect(m_loader, &services::DirectoryLoader::loadFinished, this,
                &PaneController::onLoadFinished);
    }
    if (!currentTab().path.isEmpty()) {
        reload(false);
    }
}

PaneController::~PaneController()
{
    m_alive->store(false);
}

void PaneController::setupWatcher()
{
    m_watcher = new platform::InotifyWatcher(this);
    connect(m_watcher, &platform::InotifyWatcher::directoryChanged, this,
            [this]() { reload(true); });
}

domain::TabState &PaneController::activeTabState()
{
    return m_state.tabs[m_state.activeTab];
}

bool PaneController::canGoBack() const
{
    return domain::NavigationHistory::canGoBack(currentTab());
}

bool PaneController::canGoForward() const
{
    return domain::NavigationHistory::canGoForward(currentTab());
}

bool PaneController::canGoUp() const
{
    return !domain::NavigationHistory::parentPath(currentTab().path).isEmpty();
}

void PaneController::openPath(const QString &rawPath, bool recordHistory)
{
    const QString cleaned = normalizePath(rawPath, currentTab().path);
    if (cleaned.isEmpty() || cleaned == currentTab().path) {
        return;
    }
    m_pendingSelection.clear();
    clearSelection();
    if (recordHistory) {
        domain::NavigationHistory::record(activeTabState(), cleaned);
    }
    activeTabState().path = cleaned;
    reload(false);
    emit tabListChanged();
    emit currentTabChanged();
    emit historyChanged();
}

void PaneController::openInNewTab(const QString &rawPath, bool activate)
{
    const QString cleaned = normalizePath(rawPath, currentTab().path);
    if (cleaned.isEmpty()) {
        return;
    }
    const domain::TabState &current = currentTab();
    domain::TabState tab;
    tab.path = cleaned;
    tab.viewMode = current.viewMode;
    tab.sortField = current.sortField;
    tab.sortOrder = current.sortOrder;
    tab.groupBy = current.groupBy;
    tab.showHidden = current.showHidden;
    tab.columnWidths = current.columnWidths;
    tab.hiddenColumns = current.hiddenColumns;

    const int insertAt = m_state.activeTab + 1;
    m_state.tabs.insert(insertAt, tab);
    emit tabListChanged();
    if (!activate) {
        return;
    }
    m_state.activeTab = insertAt;
    clearSelection();
    reload(false);
    emit currentTabChanged();
    emit historyChanged();
}

void PaneController::activateTab(int index)
{
    if (index < 0 || index >= m_state.tabs.size() || index == m_state.activeTab) {
        return;
    }
    m_state.activeTab = index;
    clearSelection();
    reload(false);
    emit tabListChanged();
    emit currentTabChanged();
    emit historyChanged();
    emit viewStateChanged();
}

void PaneController::closeTab(int index)
{
    if (m_state.tabs.size() <= 1 || index < 0 || index >= m_state.tabs.size()) {
        return;
    }
    const int oldActive = m_state.activeTab;
    m_state.tabs.removeAt(index);
    if (index < m_state.activeTab) {
        --m_state.activeTab;
    } else if (m_state.activeTab >= m_state.tabs.size()) {
        m_state.activeTab = m_state.tabs.size() - 1;
    }
    emit tabListChanged();
    if (index == oldActive) {
        clearSelection();
        reload(false);
        emit currentTabChanged();
        emit historyChanged();
        emit viewStateChanged();
    }
}

void PaneController::cycleTab(int delta)
{
    const int count = m_state.tabs.size();
    if (count <= 1) {
        return;
    }
    int next = (m_state.activeTab + delta) % count;
    if (next < 0) {
        next += count;
    }
    activateTab(next);
}

bool PaneController::goBack()
{
    domain::TabState &tab = activeTabState();
    if (!domain::NavigationHistory::goBack(tab)) {
        return false;
    }
    clearSelection();
    reload(false);
    emit tabListChanged();
    emit currentTabChanged();
    emit historyChanged();
    return true;
}

bool PaneController::goForward()
{
    domain::TabState &tab = activeTabState();
    if (!domain::NavigationHistory::goForward(tab)) {
        return false;
    }
    clearSelection();
    reload(false);
    emit tabListChanged();
    emit currentTabChanged();
    emit historyChanged();
    return true;
}

bool PaneController::goUp()
{
    domain::TabState &tab = activeTabState();
    if (!domain::NavigationHistory::goUp(tab)) {
        return false;
    }
    clearSelection();
    reload(false);
    emit tabListChanged();
    emit currentTabChanged();
    emit historyChanged();
    return true;
}

void PaneController::refresh()
{
    reload(true);
}

void PaneController::reload(bool keepContent)
{
    const domain::TabState &tab = currentTab();
    ++m_orderSeq;
    m_error.clear();
    if (tab.path.isEmpty()) {
        m_loading = false;
        m_entries.clear();
        m_order = domain::ViewOrder();
        emit viewChanged();
        return;
    }
    if (!keepContent) {
        m_entries.clear();
        m_order = domain::ViewOrder();
    }
    m_loading = true;
    m_loadSeq = services::DirectoryLoader::nextRequestId();
    if (m_watcher && !services::ArchiveNavigator::isArchivePath(tab.path)) {
        m_watcher->watchPath(tab.path);
    }
    emit viewChanged();
    if (!m_loader) {
        m_loading = false;
        m_error = QStringLiteral("目录加载器不可用");
        emit viewChanged();
        return;
    }
    m_loader->requestLoad(m_loadSeq, tab.path);
}

void PaneController::onLoadFinished(quint64 requestId, const QString &path,
                                    const QList<domain::FileEntry> &entries, const QString &error)
{
    if (requestId != m_loadSeq || path != currentTab().path) {
        return;
    }
    m_error = error;
    m_entries = entries;
    if (!m_pendingSelection.isEmpty()) {
        if (parentDirectory(m_pendingSelection) == path) {
            const QString pendingName = path::displayName(m_pendingSelection);
            m_pendingSelection.clear();
            bool found = false;
            for (const domain::FileEntry &entry : entries) {
                if (entry.name == pendingName) {
                    found = true;
                    break;
                }
            }
            if (found && m_selectedNames != QStringList{pendingName}) {
                m_selectedNames = QStringList{pendingName};
                emit selectionChanged();
            }
        } else {
            m_pendingSelection.clear();
        }
    }
    QStringList existingNames;
    existingNames.reserve(entries.size());
    for (const domain::FileEntry &entry : entries) {
        existingNames.append(entry.name);
    }
    const QStringList pruned = domain::intersectExisting(m_selectedNames, existingNames);
    if (pruned != m_selectedNames) {
        m_selectedNames = pruned;
        emit selectionChanged();
    }
    if (!error.isEmpty()) {
        m_loading = false;
        m_order = domain::ViewOrder();
        emit viewChanged();
        return;
    }
    m_loading = false;
    scheduleOrder();
}

void PaneController::scheduleOrder()
{
    if (m_loading) {
        return; // 加载完成后会按最新标签状态统一排序
    }
    const quint64 token = ++m_orderSeq;
    if (m_entries.isEmpty()) {
        domain::ViewOrder empty;
        domain::ViewGroup group;
        empty.groups.append(group);
        m_order = empty;
        emit viewChanged();
        return;
    }

    PaneController *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    const QList<domain::FileEntry> entries = m_entries;
    const domain::TabState tab = currentTab();
    infra::runInPool([self, alive, token, entries, tab]() {
        auto order = std::make_shared<domain::ViewOrder>(
            services::buildViewOrder(entries, tab));
        if (!alive->load()) {
            return;
        }
        QMetaObject::invokeMethod(
            self,
            [self, token, order]() {
                if (self->m_orderSeq != token) {
                    return;
                }
                self->m_order = *order;
                emit self->viewChanged();
            },
            Qt::QueuedConnection);
    });
}

} // namespace commands
} // namespace miaolan
