#pragma once

#include <QString>

namespace miaolan {
namespace commands {

// 标签悬停预览门面：为目录标签生成富文本 tooltip（目录名 + 前若干个文件项）。
// UI 层不直接做文件 IO，读目录由本命令层完成；远程/压缩包伪路径返回空串。
class TabPreviewController
{
public:
    static QString tooltipFor(const QString &path, int maxItems = 8);
};

} // namespace commands
} // namespace miaolan
