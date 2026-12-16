#pragma once

#include <QByteArray>
#include <QString>

#include <atomic>

namespace miaolan {
namespace services {

class IndexStore;

struct ContentIndexReport {
    int indexed = 0;  // 成功读取并写入非空文本的条目数
    int skipped = 0;  // 非文本类型 / 二进制 / 空文件（写入空内容占位）
    int failed = 0;   // 读取或写入失败的条目数
    bool cancelled = false;
};

// 文本内容索引器：为已入库的本地普通文件建立可检索的文本内容（content 表）。
// 仅处理白名单文本扩展名且不超过 kMaxFileBytes；同步实现，由调用方放到后台线程执行。
class ContentIndexer
{
public:
    static constexpr qint64 kMaxFileBytes = 1024 * 1024;

    static bool isTextFile(const QString &fileNameOrPath);
    // 二进制（前 8KB 含 NUL）返回空串；优先 BOM，其次 UTF-8，UTF-8 无效时回退 GB18030。
    static QString decodeText(const QByteArray &data);

    static ContentIndexReport indexPending(IndexStore *store,
                                           const std::atomic_bool *cancel = nullptr,
                                           int limitPerRun = 2000);
};

} // namespace services
} // namespace miaolan
