#pragma once

#include <QString>
#include <QVector>

namespace miaolan {
namespace infra {

enum class ChecksumKind { Md5 = 0, Sha1 = 1, Sha256 = 2 };

// 单个文件的三种摘要（小写十六进制）。
struct ChecksumValues {
    QString md5;
    QString sha1;
    QString sha256;
};

// 分块读取文件计算三种摘要；失败返回 false 并填 error。
bool computeChecksums(const QString &path, ChecksumValues *out, QString *error = nullptr);

// 单个摘要（供校验 Sidecar 比对使用）。
QString checksumHex(const QString &path, ChecksumKind kind, QString *error = nullptr);

// 校验 Sidecar：读取同目录的 <文件名>.md5 / .sha1 / .sha256（也接受
// <文件名>.md5sum 等常见后缀），解析首个十六进制摘要并与计算结果比对。
struct SidecarCheck {
    QString file;
    ChecksumKind kind = ChecksumKind::Sha256;
    bool matched = false;
};
QVector<SidecarCheck> checkSidecars(const QString &filePath, const ChecksumValues &values);

} // namespace infra
} // namespace miaolan
