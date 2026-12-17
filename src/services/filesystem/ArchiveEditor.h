#pragma once

#include "domain/ArchiveEdit.h"

#include <functional>

namespace miaolan {
namespace services {

// 压缩包原地编辑事务引擎。libarchive 只能重建式写入，因此采用
// 「解压到临时目录 → 应用编辑 → 重新打包到临时文件 → 原子替换原包 → 失败回滚」。
// 任一环节失败都保证原压缩包保持不变（临时文件与目录会被清理）。
class ArchiveEditor
{
public:
    // 由压缩包文件名推断可写回的格式（zip / 7z / tar.gz / tar）；rar/iso 等只读格式返回 false。
    static bool writableFormat(const QString &archiveFile, QString *format, QString *error);

    // 按 actions 顺序编辑 archiveFile；progress(done,total,currentFile)，cancelled 返回 true 时中止并回滚。
    static bool edit(const domain::ArchiveEditPlan &plan,
                     const std::function<void(qint64, qint64, const QString &)> &progress,
                     const std::function<bool()> &cancelled, QString *error);
};

} // namespace services
} // namespace miaolan
