#include "commands/PaneController.h"

#include "commands/RemoteController.h"
#include "domain/RemoteModels.h"
#include "domain/Selection.h"
#include "infra/PathUtils.h"
#include "platform/linux/InotifyWatcher.h"

#include <algorithm>

namespace miaolan {
namespace commands {

bool PaneController::isRemoteTab() const
{
    return domain::isRemoteTabPath(currentTab().path);
}

QString PaneController::remoteConnectionId() const
{
    QString connectionId;
    QString remotePath;
    if (!domain::parseRemoteTabPath(currentTab().path, &connectionId, &remotePath)) {
        return QString();
    }
    return connectionId;
}

QString PaneController::remoteCurrentPath() const
{
    QString connectionId;
    QString remotePath;
    if (!domain::parseRemoteTabPath(currentTab().path, &connectionId, &remotePath)) {
        return QString();
    }
    return remotePath;
}

void PaneController::openRemote(const QString &connectionId, const QString &remotePath)
{
    const QString tabPath = domain::makeRemoteTabPath(
        connectionId, remotePath.isEmpty() ? QStringLiteral("/") : remotePath);
    if (!tabPath.isEmpty()) {
        openPath(tabPath);
    }
}

void PaneController::openRemoteInNewTab(const QString &connectionId, const QString &remotePath)
{
    const QString tabPath = domain::makeRemoteTabPath(
        connectionId, remotePath.isEmpty() ? QStringLiteral("/") : remotePath);
    if (!tabPath.isEmpty()) {
        openInNewTab(tabPath);
    }
}

void PaneController::startRemoteLoad(const QString &tabPath, bool keepContent)
{
    // 远程标签不使用本地目录加载器与 inotify。
    m_loadSeq = 0;
    if (m_watcher) {
        m_watcher->watchPath(QString());
    }
    QString connectionId;
    QString remotePath;
    if (!domain::parseRemoteTabPath(tabPath, &connectionId, &remotePath)) {
        m_remoteRequest = 0;
        m_remoteConnectionId.clear();
        m_remotePath.clear();
        m_loading = false;
        m_error = tr("远程路径无效：%1").arg(tabPath);
        m_entries.clear();
        m_order = domain::ViewOrder();
        emit viewChanged();
        return;
    }
    m_remoteConnectionId = connectionId;
    m_remotePath = remotePath;
    m_error.clear();
    if (!keepContent) {
        m_entries.clear();
        m_order = domain::ViewOrder();
    }
    m_loading = true;
    if (!m_remote) {
        m_remoteRequest = 0;
        m_loading = false;
        m_error = tr("远程控制器不可用");
        emit viewChanged();
        return;
    }
    emit viewChanged();
    // 返回的请求号用于丢弃过期列表结果；listFinished 始终排队回主线程，此处赋值安全。
    m_remoteRequest = m_remote->listRemote(connectionId, remotePath);
}

void PaneController::onRemoteListFinished(
    quint64 requestId, const QString &connectionId, const QString &remotePath,
    const QVector<domain::RemoteEntry> &entries, bool ok, const QString &error)
{
    if (m_remoteRequest == 0 || requestId != m_remoteRequest) {
        return;
    }
    if (connectionId != m_remoteConnectionId || remotePath != m_remotePath) {
        return;
    }
    m_remoteRequest = 0;
    if (!isRemoteTab()) {
        return;
    }
    QList<domain::FileEntry> list;
    if (ok) {
        list.reserve(entries.size());
        for (const domain::RemoteEntry &remote : entries) {
            domain::FileEntry entry;
            entry.name = remote.name;
            entry.isDir = remote.isDir;
            entry.isHidden = remote.name.startsWith(QLatin1Char('.'));
            entry.size = remote.isDir ? 0 : remote.size;
            entry.modifiedSecs = remote.mtime;
            list.append(entry);
        }
    }
    QString message;
    if (!ok) {
        message = error.isEmpty() ? tr("无法读取远程目录") : error;
    }
    finishLoad(currentTab().path, list, message);
}

bool PaneController::sameEntryLists(const QList<domain::FileEntry> &left,
                                    const QList<domain::FileEntry> &right)
{
    if (left.size() != right.size()) {
        return false;
    }
    auto byName = [](const domain::FileEntry &a, const domain::FileEntry &b) {
        return a.name < b.name;
    };
    QList<domain::FileEntry> a = left;
    QList<domain::FileEntry> b = right;
    std::sort(a.begin(), a.end(), byName);
    std::sort(b.begin(), b.end(), byName);
    for (int index = 0; index < a.size(); ++index) {
        const domain::FileEntry &x = a.at(index);
        const domain::FileEntry &y = b.at(index);
        if (x.name != y.name || x.isDir != y.isDir || x.isSymlink != y.isSymlink
            || x.isHidden != y.isHidden || x.size != y.size
            || x.modifiedSecs != y.modifiedSecs || x.isEmptyDir != y.isEmptyDir) {
            return false;
        }
    }
    return true;
}

void PaneController::finishLoad(const QString &path, const QList<domain::FileEntry> &entries,
                                const QString &error)
{
    const bool quiet = m_quietLoad;
    m_quietLoad = false;
    // 静默刷新且内容完全一致：不替换列表、不触发 viewChanged，避免状态栏闪「正在加载」与页面抖动。
    if (quiet && error.isEmpty() && sameEntryLists(m_entries, entries)) {
        m_loading = false;
        m_error.clear();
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
    requestFolderSizes();
}

} // namespace commands
} // namespace miaolan
