#pragma once

#include "domain/FileEntry.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {
class DirectoryLoader;
}

namespace commands {

// 文件列表的文件夹内联展开控制器：维护展开集合与子目录缓存，
// 子目录内容通过 DirectoryLoader 后台枚举，完成后发 expansionChanged 由 UI 重建树形行。
// 展开路径按当前目录的相对路径保存，便于随标签状态持久化。
class ExpansionController : public QObject
{
    Q_OBJECT

public:
    explicit ExpansionController(services::DirectoryLoader *loader, QObject *parent = nullptr);

    // 切换当前目录：目录变化时清空展开集合与子项缓存，避免路径串扰。
    void setDirectory(const QString &dir);
    QString directory() const { return m_directory; }

    bool isExpanded(const QString &absPath) const;
    void toggle(const QString &absPath);
    void collapseAll();

    const QHash<QString, QList<domain::FileEntry>> &children() const { return m_children; }
    const QSet<QString> &expanded() const { return m_expanded; }
    // 已展开目录相对当前目录的路径列表（排序后，写入 TabState）。
    QStringList relativeExpandedPaths() const;
    // 从持久化状态恢复；相同则不发信号，避免刷新循环。
    void restoreExpandedPaths(const QStringList &paths);

signals:
    void expansionChanged();

private slots:
    void onLoadFinished(quint64 requestId, const QString &path,
                        const QList<domain::FileEntry> &entries, const QString &error);

private:
    void requestChildren(const QString &absPath);

    services::DirectoryLoader *m_loader = nullptr;
    QString m_directory;
    QSet<QString> m_expanded;
    QHash<QString, QList<domain::FileEntry>> m_children;
    QHash<quint64, QString> m_pending;
    QSet<QString> m_loading;
};

} // namespace commands
} // namespace miaolan
