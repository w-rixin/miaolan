#include "commands/WorkspaceController.h"

#include "commands/CommandRegistry.h"
#include "commands/FileActions.h"
#include "commands/LanchatSendController.h"
#include "commands/PaneController.h"
#include "commands/PreviewController.h"
#include "commands/RemoteController.h"
#include "commands/TreeController.h"
#include "infra/PathUtils.h"
#include "services/browse/MountScanner.h"
#include "services/browse/PlacesProvider.h"
#include "services/filesystem/DirectoryLoader.h"
#include "services/operations/OperationEngine.h"
#include "domain/RemoteModels.h"
#include "services/preview/PreviewService.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QKeySequence>

namespace miaolan {
namespace commands {
namespace {

domain::PaneState initialPaneState(const domain::PaneState &restored)
{
    domain::PaneState state = restored;
    if (state.tabs.isEmpty()) {
        domain::TabState tab;
        tab.path = QDir::homePath();
        state.tabs.append(tab);
        state.activeTab = 0;
    }
    state.activeTab = qBound(0, state.activeTab, state.tabs.size() - 1);
    return state;
}

} // namespace

WorkspaceController::WorkspaceController(services::DirectoryLoader *loader,
                                         services::Favorites *favorites,
                                         services::OperationEngine *engine,
                                         services::PreviewService *preview,
                                         const domain::LayoutConfig &restored,
                                         RemoteController *remote, QObject *parent)
    : QObject(parent),
      m_favorites(favorites),
      m_remote(remote),
      m_activePane(qBound(0, restored.activePane, 1)),
      m_dualPane(restored.dualPane),
      m_previewVisible(restored.previewVisible)
{
    m_panes[0] = new PaneController(loader, m_remote, initialPaneState(restored.panes[0]), this);
    m_panes[1] = new PaneController(loader, m_remote, initialPaneState(restored.panes[1]), this);
    m_tree = new TreeController(loader, this);
    m_fileActions = new FileActions(engine, this, this);
    m_lanchatSend = new LanchatSendController(this);
    m_previewControllers[0] = new PreviewController(preview, this);
    m_previewControllers[1] = new PreviewController(preview, this);
    if (engine) {
        connect(engine, &services::OperationEngine::taskFinished, this,
                [this](quint64, bool, bool, const QString &) {
                    for (PaneController *paneController : m_panes) {
                        if (paneController) {
                            paneController->refreshQuiet();
                        }
                    }
                });
    }
    if (m_remote) {
        connect(m_remote, &RemoteController::connectionsChanged, this,
                &WorkspaceController::placesChanged);
    }

    for (int size : restored.splitterSizes) {
        if (size > 0) {
            m_splitterSizes.append(size);
        }
    }

    if (!m_dualPane) {
        m_activePane = 0;
    }

    for (PaneController *paneController : m_panes) {
        connect(paneController, &PaneController::tabListChanged, this,
                [this]() { emit layoutChanged(); });
        connect(paneController, &PaneController::currentTabChanged, this,
                [this, paneController]() {
                    emit layoutChanged();
                    if (m_linkBrowse && !m_linking && m_dualPane) {
                        syncLinkedBrowse(paneController);
                    }
                });
        connect(paneController, &PaneController::viewStateChanged, this,
                [this]() { emit layoutChanged(); });
        connect(paneController, &PaneController::historyChanged, this,
                [this]() { emit layoutChanged(); });
    }
}

WorkspaceController::~WorkspaceController() = default;

PaneController *WorkspaceController::pane(int index) const
{
    return (index == 0 || index == 1) ? m_panes[index] : nullptr;
}

PaneController *WorkspaceController::activePaneController() const
{
    return pane(m_activePane);
}

PreviewController *WorkspaceController::previewController(int index) const
{
    return (index == 0 || index == 1) ? m_previewControllers[index] : nullptr;
}

void WorkspaceController::setPreviewVisible(bool visible)
{
    if (m_previewVisible == visible) {
        return;
    }
    m_previewVisible = visible;
    emit previewVisibleChanged(m_previewVisible);
}

void WorkspaceController::setActivePane(int index)
{
    if ((index != 0 && index != 1) || index == m_activePane) {
        return;
    }
    if (index == 1 && !m_dualPane) {
        return;
    }
    m_activePane = index;
    emit activePaneChanged(m_activePane);
    emit layoutChanged();
}

void WorkspaceController::setDualPane(bool dual)
{
    if (m_dualPane == dual) {
        return;
    }
    m_dualPane = dual;
    if (!dual && m_activePane == 1) {
        m_activePane = 0;
        emit activePaneChanged(m_activePane);
    }
    emit dualPaneChanged(m_dualPane);
    emit layoutChanged();
}

void WorkspaceController::setLinkBrowse(bool enabled)
{
    if (m_linkBrowse == enabled) {
        return;
    }
    m_linkBrowse = enabled;
    emit layoutChanged();
}

void WorkspaceController::syncLinkedBrowse(PaneController *source)
{
    if (!m_dualPane || !source) {
        return;
    }
    PaneController *other = source == m_panes[0] ? m_panes[1] : m_panes[0];
    if (!other || other->isRemoteTab() || source->isRemoteTab()) {
        return;
    }
    const QString current = path::clean(source->currentTab().path);
    if (current.isEmpty()) {
        return;
    }
    const QString name = path::displayName(current);
    const QString otherDir = path::clean(other->currentTab().path);
    if (name.isEmpty() || otherDir.isEmpty()) {
        return;
    }
    const QString candidate = path::child(otherDir, name);
    if (candidate == other->currentTab().path) {
        return;
    }
    QDir dir(otherDir);
    if (!dir.exists(name)) {
        return;
    }
    m_linking = true;
    other->openPath(candidate);
    m_linking = false;
}

bool WorkspaceController::isFavorite(const QString &path) const
{
    return m_favorites && m_favorites->contains(path);
}

void WorkspaceController::toggleFavorite(const QString &path)
{
    if (!m_favorites) {
        return;
    }
    if (m_favorites->contains(path)) {
        m_favorites->remove(path);
    } else {
        m_favorites->add(path);
    }
    saveFavorites();
    emit placesChanged();
}

void WorkspaceController::saveFavorites()
{
    if (!m_favorites) {
        return;
    }
    QString error;
    if (!m_favorites->save(&error)) {
        qWarning().noquote() << QStringLiteral("[favorites] %1").arg(error);
    }
}

QStringList WorkspaceController::subdirectories(const QString &path, int limit) const
{
    QStringList names;
    if (path.isEmpty() || limit <= 0) {
        return names;
    }
    QDir dir(path);
    if (!dir.exists()) {
        return names;
    }
    dir.setFilter(QDir::Dirs | QDir::NoDotAndDotDot);
    dir.setSorting(QDir::Name | QDir::IgnoreCase);
    const QFileInfoList entries = dir.entryInfoList();
    for (const QFileInfo &info : entries) {
        if (names.size() >= limit) {
            break;
        }
        names.append(info.fileName());
    }
    return names;
}

QList<domain::Place> WorkspaceController::places() const
{
    if (!m_favorites) {
        return QList<domain::Place>();
    }
    QList<domain::Place> places = services::PlacesProvider::build(*m_favorites);
    // 已配置的远程连接（FTP/SFTP/WebDAV 等）挂到「设备」分组末尾，
    // 与本地磁盘/光驱放在一起，点击直接在面板打开（3.4.5：原「网络」分组不易发现）。
    if (m_remote) {
        for (const domain::RemoteConnection &connection : m_remote->connections()) {
            domain::Place place;
            place.section = QStringLiteral("设备");
            place.name = connection.name.trimmed().isEmpty() ? connection.host
                                                             : connection.name.trimmed();
            place.path = domain::makeRemoteTabPath(connection.id, QStringLiteral("/"));
            place.iconName = QStringLiteral("network-server");
            places.append(place);
        }
    }
    return places;
}

QString WorkspaceController::mountNetworkLocation(const QString &url, QString *error) const
{
    return services::MountScanner::mountNetworkLocation(url, error);
}

void WorkspaceController::noteVisitedPath(const QString &path)
{
    if (path.isEmpty() || !path.startsWith(QLatin1Char('/'))) {
        return;
    }
    if (!m_recentPaths.isEmpty() && m_recentPaths.first() == path) {
        return;
    }
    m_recentPaths.removeAll(path);
    m_recentPaths.prepend(path);
    while (m_recentPaths.size() > 10) {
        m_recentPaths.removeLast();
    }
    emit recentPathsChanged();
}

void WorkspaceController::openLocations(const QStringList &paths)
{
    if (paths.isEmpty()) {
        return;
    }
    if (m_panes[0]) {
        m_panes[0]->openPath(paths.at(0));
    }
    if (paths.size() > 1 && m_panes[1]) {
        m_panes[1]->openPath(paths.at(1));
    }
}

void WorkspaceController::registerCommands(CommandRegistry *registry)
{
    if (!registry) {
        return;
    }
    m_registry = registry;
    auto withViewMode = [this](domain::ViewMode mode) {
        return [this, mode]() {
            if (PaneController *target = activePaneController()) {
                target->setViewMode(mode);
            }
        };
    };
    const auto key = [](const char *text) { return QKeySequence(QString::fromLatin1(text)); };

    registry->registerCommand(QStringLiteral("nav.back"), tr("后退"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->goBack();
        }
    }, key("Alt+Left"));
    registry->registerCommand(QStringLiteral("nav.forward"), tr("前进"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->goForward();
        }
    }, key("Alt+Right"));
    registry->registerCommand(QStringLiteral("nav.up"), tr("上一级"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->goUp();
        }
    }, key("Alt+Up"));
    registry->registerCommand(QStringLiteral("nav.refresh"), tr("刷新"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->refresh();
        }
    }, key("F5"));
    registry->registerCommand(QStringLiteral("nav.new_tab"), tr("新标签页"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->openInNewTab(target->currentTab().path);
        }
    }, key("Ctrl+T"));
    registry->registerCommand(QStringLiteral("nav.close_tab"), tr("关闭标签页"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->closeTab(target->state().activeTab);
        }
    }, key("Ctrl+W"));
    registry->registerCommand(QStringLiteral("view.mode.details"), tr("详细信息"),
                              withViewMode(domain::ViewMode::Details), key("Ctrl+1"));
    registry->registerCommand(QStringLiteral("view.mode.icons"), tr("大图标"),
                              withViewMode(domain::ViewMode::Icons), key("Ctrl+2"));
    registry->registerCommand(QStringLiteral("view.mode.columns"), tr("分栏视图"),
                              withViewMode(domain::ViewMode::Columns), key("Ctrl+3"));
    registry->registerCommand(QStringLiteral("view.toggle_hidden"), tr("显示隐藏文件"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->setShowHidden(!target->currentTab().showHidden);
        }
    }, key("Ctrl+H"));
    registry->registerCommand(QStringLiteral("pane.toggle_dual"), tr("双栏模式"),
                              [this]() { setDualPane(!m_dualPane); });
    registry->registerCommand(QStringLiteral("view.link_browse"), tr("双栏联动浏览"), [this]() {
        setLinkBrowse(!m_linkBrowse);
    });
    registry->registerCommand(QStringLiteral("view.toggle_preview"), tr("预览面板"), [this]() {
        setPreviewVisible(!m_previewVisible);
    }, key("Ctrl+P"));

    registry->registerCommand(QStringLiteral("edit.select_all"), tr("全选"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->selectAll();
        }
    }, key("Ctrl+A"));
    registry->registerCommand(QStringLiteral("edit.invert_selection"), tr("反选"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->invertSelection();
        }
    }, key("Ctrl+Shift+I"));
    registry->registerCommand(QStringLiteral("edit.clear_selection"), tr("清空选择"), [this]() {
        if (PaneController *target = activePaneController()) {
            target->clearSelection();
        }
    });
}

bool WorkspaceController::executeCommand(const QString &id) const
{
    return m_registry && m_registry->execute(id);
}

} // namespace commands
} // namespace miaolan
