#pragma once

#include <QString>
#include <QTreeView>

namespace miaolan {
namespace commands {
class TreeController;
}

namespace ui {

class FolderTreeModel;

// 目录树控件：懒加载模型 + 单击目录导航。
class FolderTreeWidget : public QTreeView
{
    Q_OBJECT

public:
    explicit FolderTreeWidget(commands::TreeController *source, QWidget *parent = nullptr);
    // 同步到指定目录：自动展开祖先节点（必要时按需加载），找不到时静默忽略。
    void setCurrentPath(const QString &path);

signals:
    void pathActivated(const QString &path);

private slots:
    void onClicked(const QModelIndex &index);

private:
    void tryReveal();

    FolderTreeModel *m_treeModel = nullptr;
    QString m_pendingPath;
};

} // namespace ui
} // namespace miaolan
