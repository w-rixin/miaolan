#pragma once

#include <QByteArray>
#include <QString>

namespace miaolan {
namespace infra {

// 严格校验 UTF-8 字节序列（拒绝过长编码、代理区与超出 Unicode 范围的码点）。
bool isValidUtf8(const QByteArray &bytes);

// 解码历史文件名/文本字节：合法 UTF-8 直接用；否则按 GB18030（兼容 GBK/GB2312）解码；
// 再失败退回本地 8 位编码。用于国产环境大量 GBK 压缩包文件名/文本文件。
QString decodeLegacyName(const QByteArray &bytes);

// 解码文本文件内容：识别 UTF-8 / UTF-16 BOM，其次 UTF-8，其次 GB18030，最后本地编码。
QString decodeTextBytes(const QByteArray &data);

} // namespace infra
} // namespace miaolan
