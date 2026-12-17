#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

namespace miaolan {
namespace services {
namespace lan {

// 一个待发送文件：sourcePath 为本机绝对路径，relPath 为接收箱内的相对路径。
struct LanFileSpec {
    QString sourcePath;
    QString relPath;
    qint64 size = 0;
};

// 把用户选中的文件/目录展开成扁平文件清单：目录递归（跳过符号链接），
// relPath 形如 "目录名/子目录/文件"，供接收端在接收箱内重建目录结构。
QVector<LanFileSpec> flattenLanPaths(const QStringList &paths);

// 把任意 relPath 规整为安全的接收箱内相对路径：分隔符统一、拒绝绝对路径与盘符、
// 丢弃 . / .. 片段；结果为空时回退为 "未命名文件"。
QString safeLanRelPath(const QString &raw);

// 安全闸门：判断原始 relPath 是否"恶意"（含 .. 片段、绝对路径/盘符、NUL 字符）。
// 接收端在落盘前用它拒绝伪造 Offer，而不是静默改写；true 表示应拒绝整个传输。
bool isUnsafeLanRelPath(const QString &raw);

// 安全闸门：判断 targetPath（绝对路径）是否安全落在 inboxDir 内。
// 同时校验从 inbox 到目标的每一级目录都不是符号链接，防止接收箱内预置符号链接逃逸。
bool isLanPathInsideInbox(const QString &inboxDir, const QString &targetPath);

// 续传匹配键：同一 relPath + size 视为同一个逻辑文件，用于 .part 与 sidecar 比对。
QString lanResumeKey(const QString &relPath, qint64 size);

// 接收箱内目标路径：target 为未去重的规整路径；uniqueInboxPath 在同名已存在时加 " (1)"。
QString lanTargetPath(const QString &inboxDir, const QString &relPath);
QString uniqueInboxPath(const QString &inboxDir, const QString &relPath);

// 续传候选路径：未去重基址 + " (1)" … " (maxIndex)"，供扫描 .part.meta 找回被改名的临时文件。
QStringList lanInboxCandidates(const QString &inboxDir, const QString &relPath, int maxIndex = 32);

} // namespace lan
} // namespace services
} // namespace miaolan
