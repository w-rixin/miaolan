#pragma once

#include "domain/FileEntry.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <atomic>
#include <memory>

namespace miaolan {
namespace services {
class DirectoryLoader;
}

namespace commands {

// 目录树的数据入口：按目录异步加载子目录列表（过滤掉文件），供 FolderTreeModel 展开使用。
class TreeController : public QObject
{
    Q_OBJECT

public:
    explicit TreeController(services::DirectoryLoader *loader, QObject *parent = nullptr);
    ~TreeController() override;

    void requestChildren(const QString &path);

signals:
    void childrenReady(const QString &path, const QStringList &subdirectories);

private slots:
    void onLoadFinished(quint64 requestId, const QString &path,
                        const QList<miaolan::domain::FileEntry> &entries, const QString &error);

private:
    services::DirectoryLoader *m_loader = nullptr;
    QHash<quint64, QString> m_pending;
    std::shared_ptr<std::atomic_bool> m_alive;
};

} // namespace commands
} // namespace miaolan
