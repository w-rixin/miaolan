#include "ui/fileview/FileListModel.h"

#include "domain/RemoteModels.h"
#include "infra/PathUtils.h"

#include <QDataStream>
#include <QIODevice>
#include <QMimeData>
#include <QSet>
#include <QUrl>

namespace miaolan {
namespace ui {

void FileListModel::appendEntryRow(int entryIndex, int groupIndex)
{
    Row row;
    row.entryIndex = entryIndex;
    row.groupIndex = groupIndex;
    m_rows.append(row);
    if (entryIndex < 0 || entryIndex >= m_entries.size() || m_directoryPath.isEmpty()) {
        return;
    }
    const domain::FileEntry &entry = m_entries.at(entryIndex);
    if (!entry.isDir) {
        return;
    }
    // 只有处于展开状态的文件夹才接上子行；m_children 只是缓存，
    // 折叠后缓存仍在，若无条件追加会导致「展开后无法折叠」。
    const QString childPath = path::child(m_directoryPath, entry.name);
    if (m_expanded.contains(childPath)) {
        appendChildRows(childPath, 1);
    }
}

void FileListModel::appendChildRows(const QString &dirPath, int depth)
{
    if (depth > 4) {
        return;
    }
    const auto it = m_children.constFind(dirPath);
    if (it == m_children.constEnd()) {
        return;
    }
    const QList<domain::FileEntry> &list = it.value();
    for (int index = 0; index < list.size(); ++index) {
        Row row;
        row.childIndex = index;
        row.parentPath = dirPath;
        row.depth = depth;
        m_rows.append(row);
        const domain::FileEntry &child = list.at(index);
        if (child.isDir) {
            const QString childPath = path::child(dirPath, child.name);
            if (m_expanded.contains(childPath)) {
                appendChildRows(childPath, depth + 1);
            }
        }
    }
}

void FileListModel::rebuildRows()
{
    m_rows.clear();
    if (m_hideGroupHeaders || !m_order.hasGroupTitles()) {
        m_rows.reserve(m_order.order.size());
        for (int entryIndex : m_order.order) {
            appendEntryRow(entryIndex, -1);
        }
        return;
    }

    for (int groupIndex = 0; groupIndex < m_order.groups.size(); ++groupIndex) {
        const domain::ViewGroup &group = m_order.groups.at(groupIndex);
        Row header;
        header.groupIndex = groupIndex;
        m_rows.append(header);
        const int end = qMin(group.end, m_order.order.size());
        for (int i = group.begin; i < end; ++i) {
            appendEntryRow(m_order.order.at(i), groupIndex);
        }
    }
}

bool FileListModel::isGroupRow(int row) const
{
    return row >= 0 && row < m_rows.size() && m_rows.at(row).entryIndex < 0
           && m_rows.at(row).childIndex < 0;
}

QString FileListModel::pathAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return QString();
    }
    return data(index(row, 0), EntryPathRole).toString();
}

int FileListModel::entryIndexAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return -1;
    }
    return m_rows.at(row).entryIndex;
}

int FileListModel::rowForEntryIndex(int entryIndex) const
{
    if (entryIndex < 0) {
        return -1;
    }
    for (int row = 0; row < m_rows.size(); ++row) {
        if (m_rows.at(row).entryIndex == entryIndex) {
            return row;
        }
    }
    return -1;
}

int FileListModel::rowForName(const QString &name) const
{
    for (int index = 0; index < m_entries.size(); ++index) {
        if (m_entries.at(index).name == name) {
            return rowForEntryIndex(index);
        }
    }
    return -1;
}

QStringList FileListModel::mimeTypes() const
{
    return QStringList{QStringLiteral("text/uri-list"), QStringLiteral("text/plain"),
                       QStringLiteral("application/x-miaolan-paths")};
}

QMimeData *FileListModel::mimeData(const QModelIndexList &indexes) const
{
    QStringList paths;
    QSet<int> seenRows;
    for (const QModelIndex &index : indexes) {
        if (!index.isValid() || seenRows.contains(index.row())) {
            continue;
        }
        seenRows.insert(index.row());
        const QString itemPath = pathAt(index.row());
        if (itemPath.isEmpty()) {
            continue;
        }
        paths.append(itemPath);
    }
    if (paths.isEmpty()) {
        return nullptr;
    }
    auto *mime = new QMimeData();
    QList<QUrl> urls;
    for (const QString &item : paths) {
        // 远程伪路径不是本地文件，仅通过内部负载传递，避免外部程序收到无效 URL。
        if (!domain::isRemoteTabPath(item)) {
            urls.append(QUrl::fromLocalFile(item));
        }
    }
    if (!urls.isEmpty()) {
        mime->setUrls(urls);
    }
    mime->setText(paths.join(QLatin1Char('\n')));
    QByteArray payload;
    QDataStream stream(&payload, QIODevice::WriteOnly);
    stream << m_dragSourceId << paths;
    mime->setData(QStringLiteral("application/x-miaolan-paths"), payload);
    return mime;
}

Qt::DropActions FileListModel::supportedDragActions() const
{
    return Qt::CopyAction | Qt::MoveAction;
}

} // namespace ui
} // namespace miaolan
