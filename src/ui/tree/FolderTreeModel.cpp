#include "ui/tree/FolderTreeModel.h"

#include "commands/TreeController.h"
#include "infra/PathUtils.h"
#include "ui/fileview/IconProvider.h"

namespace miaolan {
namespace ui {

FolderTreeModel::FolderTreeModel(commands::TreeController *source, QObject *parent)
    : QAbstractItemModel(parent),
      m_source(source)
{
    m_root = new Node();
    m_root->loaded = true;
    auto *filesystemRoot = new Node();
    filesystemRoot->name = QStringLiteral("/");
    filesystemRoot->path = QStringLiteral("/");
    filesystemRoot->parent = m_root;
    m_root->children.append(filesystemRoot);
    m_byPath.insert(filesystemRoot->path, filesystemRoot);

    if (m_source) {
        connect(m_source, &commands::TreeController::childrenReady, this,
                &FolderTreeModel::onChildrenReady);
    }
}

FolderTreeModel::~FolderTreeModel()
{
    destroyNode(m_root);
}

void FolderTreeModel::destroyNode(Node *node)
{
    if (!node) {
        return;
    }
    for (Node *child : node->children) {
        destroyNode(child);
    }
    delete node;
}

FolderTreeModel::Node *FolderTreeModel::nodeFor(const QModelIndex &index) const
{
    if (!index.isValid()) {
        return m_root;
    }
    return static_cast<Node *>(index.internalPointer());
}

QModelIndex FolderTreeModel::indexForNode(Node *node) const
{
    if (!node || !node->parent || node == m_root) {
        return QModelIndex();
    }
    const int row = node->parent->children.indexOf(node);
    if (row < 0) {
        return QModelIndex();
    }
    return createIndex(row, 0, node);
}

QModelIndex FolderTreeModel::index(int row, int column, const QModelIndex &parent) const
{
    if (!hasIndex(row, column, parent)) {
        return QModelIndex();
    }
    Node *parentNode = nodeFor(parent);
    if (!parentNode || row < 0 || row >= parentNode->children.size()) {
        return QModelIndex();
    }
    return createIndex(row, column, parentNode->children.at(row));
}

QModelIndex FolderTreeModel::parent(const QModelIndex &child) const
{
    if (!child.isValid()) {
        return QModelIndex();
    }
    Node *node = nodeFor(child);
    if (!node || !node->parent || node->parent == m_root) {
        return QModelIndex();
    }
    return indexForNode(node->parent);
}

int FolderTreeModel::rowCount(const QModelIndex &parent) const
{
    if (parent.column() > 0) {
        return 0;
    }
    Node *node = nodeFor(parent);
    return node ? node->children.size() : 0;
}

int FolderTreeModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return 1;
}

QVariant FolderTreeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) {
        return QVariant();
    }
    const Node *node = nodeFor(index);
    if (!node || node == m_root) {
        return QVariant();
    }
    switch (role) {
    case Qt::DisplayRole:
        return node->name;
    case Qt::DecorationRole:
        return folderIcon();
    case Qt::ToolTipRole:
        return node->path;
    default:
        return QVariant();
    }
}

bool FolderTreeModel::hasChildren(const QModelIndex &parent) const
{
    if (parent.column() > 0) {
        return false;
    }
    Node *node = nodeFor(parent);
    if (!node) {
        return false;
    }
    if (node == m_root || !node->loaded) {
        return true;
    }
    return !node->children.isEmpty();
}

bool FolderTreeModel::canFetchMore(const QModelIndex &parent) const
{
    Node *node = nodeFor(parent);
    return node && node != m_root && !node->loaded && !node->loading;
}

void FolderTreeModel::fetchMore(const QModelIndex &parent)
{
    if (!canFetchMore(parent) || !m_source) {
        return;
    }
    Node *node = nodeFor(parent);
    node->loading = true;
    m_source->requestChildren(node->path);
}

QString FolderTreeModel::pathForIndex(const QModelIndex &index) const
{
    Node *node = nodeFor(index);
    if (!node || node == m_root) {
        return QString();
    }
    return node->path;
}

QModelIndex FolderTreeModel::indexForPath(const QString &path) const
{
    return indexForNode(m_byPath.value(path, nullptr));
}

void FolderTreeModel::onChildrenReady(const QString &dirPath,
                                      const QStringList &subdirectories)
{
    Node *node = m_byPath.value(dirPath, nullptr);
    if (!node) {
        return;
    }
    node->loading = false;
    node->loaded = true;
    if (subdirectories.isEmpty()) {
        return;
    }

    const QModelIndex parentIndex = indexForNode(node);
    beginInsertRows(parentIndex, 0, subdirectories.size() - 1);
    for (const QString &name : subdirectories) {
        auto *child = new Node();
        child->name = name;
        child->path = path::child(node->path, name);
        child->parent = node;
        node->children.append(child);
        m_byPath.insert(child->path, child);
    }
    endInsertRows();
}

} // namespace ui
} // namespace miaolan
