#pragma once

#include <QByteArray>
#include <QString>

namespace miaolan {
namespace services {

enum class DocumentKind {
    Text,
    Markdown,
    Word,
    Excel,
    PowerPoint,
};

// 新建文档模板：生成可直接被 Office/WPS/LibreOffice 打开的最小有效内容。
class DocumentTemplate
{
public:
    static QString extension(DocumentKind kind);
    static QString defaultBaseName(DocumentKind kind);
    // 返回文件初始字节：纯文本为 UTF-8 文本；docx/xlsx/pptx 为内存中构建的 ZIP 包。
    static QByteArray content(DocumentKind kind);
};

} // namespace services
} // namespace miaolan
