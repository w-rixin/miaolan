#pragma once

#include "domain/RemoteModels.h"
#include "domain/SearchModels.h"

#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>

namespace miaolan {
namespace services {

class IndexStore;

// 远程目录列表函数（默认走 RemoteClient；测试可注入内存目录树）。
using RemoteListFn =
    std::function<bool(const domain::RemoteConnection &, const QString &remotePath,
                       const QString &password, QVector<domain::RemoteEntry> *out,
                       QString *error)>;

struct RemoteScanReport {
    QVector<domain::EntryRecord> entries;
    int scanned = 0;     // 已收录的条目数
    int failedDirs = 0;  // 读取失败的子目录数（根目录失败记入 error）
    bool cancelled = false;
    QString error;       // 致命错误（根目录不可读/路径非法/超出上限），非空时不写索引
};

// 远程索引器（FTP / FTPS / SFTP）：递归列目录生成索引条目（absPath 使用 remote:// 伪路径），
// 并将扫描结果增量写入索引库。全部为同步阻塞实现，由调用方放到后台线程执行。
class RemoteIndexer
{
public:
    static constexpr int kMaxEntries = 200000;

    // 数据源 uri / 远程根目录对应的面板伪路径：remote://<连接 ID><远程路径>。
    static QString sourceUri(const QString &connectionId, const QString &remotePath);

    static RemoteScanReport scan(
        const domain::RemoteConnection &connection, const QString &password,
        const QString &remoteRoot, const QStringList &excludes, const std::atomic_bool *cancel,
        const RemoteListFn &lister = RemoteListFn(),
        const std::function<void(int scanned, const QString &currentDir)> &progress = {});

    // 写入索引：同名文件按大小/修改时间增量更新，远程侧已删除的条目从索引移除；
    // 成功后更新数据源的最后同步时间与状态。
    static bool apply(IndexStore *store, const domain::RemoteConnection &connection,
                      const QString &remoteRoot, const RemoteScanReport &report,
                      int *changed = nullptr, QString *error = nullptr);
};

} // namespace services
} // namespace miaolan
