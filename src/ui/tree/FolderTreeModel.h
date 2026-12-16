#pragma once

#include <QAbstractItemModel>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace commands {
class TreeController;
}

namespace ui {

// 目录树模型：只显示目录，按需懒加载子目录（通过 TreeController 异步枚举）。
class FolderTreeModel : public QAbstractItemModel
{
    Q_OBJECT

public:
    explicit FolderTreeModel(commands::TreeController *source, QObject *parent = nullptr);
    ~FolderTreeModel() override;

    QModelIndex index(int row, int column,
                      const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool hasChildren(const QModelIndex &parent = QModelIndex()) const override;
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

    QString pathForIndex(const QModelIndex &index) const;
    QModelIndex indexForPath(const QString &path) const;

private slots:
    void onChildrenReady(const QString &dirPath, const QStringList &subdirectories);

private:
    struct Node {
        QString name;
        QString path;
        Node *parent = nullptr;
        bool loaded = false;
        bool loading = false;
        QList<Node *> children;
    };

    Node *nodeFor(const QModelIndex &index) const;
    QModelIndex indexForNode(Node *node) const;
    void destroyNode(Node *node);

    Node *m_root = nullptr;
    commands::TreeController *m_source = nullptr;
    QHash<QString, Node *> m_byPath;
};

} // namespace ui
} // namespace miaolan
