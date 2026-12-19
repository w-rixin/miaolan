#pragma once

#include <QString>
#include <QStringList>

namespace miaolan {
namespace commands {

// 文本文件原地编辑的命令层门面：UI 不直接做文件 IO，读写经此类。
// 编码沿用 infra::TextCodec 的识别规则（UTF-8/UTF-16 BOM、UTF-8、GB18030、本地编码），
// 保存时写回 UTF-8（带 BOM 的文件保留 BOM），避免国产环境中文乱码。
class TextEditController
{
public:
    // 是否适合用内置文本编辑器打开：按扩展名白名单 + 内容二进制检测。
    static bool isEditableText(const QString &path);
    // 读取文本；失败返回 false 并写入 error。binary 为 true 表示检测到二进制内容。
    static bool read(const QString &path, QString *text, bool *hadBom, QString *error);
    // 原子写回文本（UTF-8，可保留 BOM）；失败返回 false 并写入 error。
    static bool write(const QString &path, const QString &text, bool keepBom, QString *error);
    // 常见可编辑文本扩展名（小写，含点）。
    static QStringList editableExtensions();
};

} // namespace commands
} // namespace miaolan
