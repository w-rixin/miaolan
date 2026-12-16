#pragma once

#include "domain/RemoteModels.h"
#include "services/remote/RemoteClient.h"

#include <QString>
#include <QVector>

#include <functional>

namespace miaolan {
namespace services {

struct RemoteTransferReport {
    int files = 0;
    int directories = 0;
    int failed = 0;
    QString firstError;
    bool ok() const { return failed == 0 && firstError.isEmpty(); }
};

// 传输进度：done/total 为当前项字节数（total 未知时为 0），label 为当前项名称或相对路径。
using RemoteTransferProgressFn = std::function<void(qint64 done, qint64 total,
                                                     const QString &label)>;

// 传输所需的远程操作集合（默认走 RemoteClient；测试可注入内存实现）。
struct RemoteTransferOps {
    using ListFn = std::function<bool(const domain::RemoteConnection &, const QString &remotePath,
                                      const QString &password,
                                      QVector<domain::RemoteEntry> *out, QString *error)>;
    using DownloadFn = std::function<bool(const domain::RemoteConnection &,
                                          const QString &remotePath, const QString &localPath,
                                          const QString &password, bool resume,
                                          const RemoteProgressFn &progress, QString *error)>;
    using UploadFn = std::function<bool(const domain::RemoteConnection &,
                                        const QString &localPath, const QString &remotePath,
                                        const QString &password, bool resume,
                                        const RemoteProgressFn &progress, QString *error)>;
    using MkdirFn = std::function<bool(const domain::RemoteConnection &, const QString &remotePath,
                                       const QString &password, QString *error)>;

    ListFn list;
    DownloadFn download;
    UploadFn upload;
    MkdirFn makeDirectory;

    static RemoteTransferOps defaults();
};

// 递归上传/下载：支持整目录（目录层级有上限）、失败项计数不中断，进度按当前项回报。
class RemoteTransfer
{
public:
    static constexpr int kMaxDepth = 32;

    // 下载单个远程路径：文件下载到 localDir/<name>；目录递归下载到 localDir/<name>/。
    // report 采用累加语义（不清零），返回本次是否全部成功。
    static bool download(const domain::RemoteConnection &connection, const QString &password,
                         const QString &remotePath, const QString &localDir, bool resume,
                         const RemoteTransferProgressFn &progress, RemoteTransferReport *report,
                         const RemoteTransferOps &ops = RemoteTransferOps::defaults());

    // 上传单个本地路径：文件上传到 remoteDir/<name>；目录递归创建远程目录并上传到 remoteDir/<name>/。
    static bool upload(const domain::RemoteConnection &connection, const QString &password,
                       const QString &localPath, const QString &remoteDir, bool resume,
                       const RemoteTransferProgressFn &progress, RemoteTransferReport *report,
                       const RemoteTransferOps &ops = RemoteTransferOps::defaults());

    // 通过父目录列表判断远程路径类型；未找到时 found=false（调用方按文件处理）。
    static bool lookup(const domain::RemoteConnection &connection, const QString &password,
                       const QString &remotePath, const RemoteTransferOps &ops,
                       domain::RemoteEntry *entry, bool *found, QString *error = nullptr);
};

} // namespace services
} // namespace miaolan
