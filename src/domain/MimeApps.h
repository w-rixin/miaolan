#pragma once

#include <QString>

namespace miaolan {
namespace domain {

// freedesktop mimeapps.list 的纯文本编辑（无 IO）：只改 [Default Applications] 段的
// inode/directory 键，其余段、注释与行序原样保留，保证可与系统设置/其他文件管理器共存。

// desktop id 是否合法：非空、以 ".desktop" 结尾、不含路径分隔符与空白。
bool isValidDesktopId(const QString &desktopId);

// 在 [Default Applications] 段把 inode/directory 设为 desktopId；缺段时追加。返回新内容。
QString setDirectoryDefault(const QString &content, const QString &desktopId,
                            bool *changed = nullptr);

// 移除 [Default Applications] 段的 inode/directory 行（恢复由系统/其他关联决定）。返回新内容。
QString clearDirectoryDefault(const QString &content, bool *changed = nullptr);

// [Default Applications] 段当前 inode/directory 的首个值（去空白；无则空串）。
QString directoryDefault(const QString &content);

// 当前默认值是否等于 desktopId。
bool isDirectoryDefault(const QString &content, const QString &desktopId);

// 在 [Added Associations] 段确保 inode/directory 的关联列表包含 desktopId（分号结尾）。
// 部分麒麟/Peony 镜像除 Default Applications 外还需此项才认该处理器。
QString addDirectoryAssociation(const QString &content, const QString &desktopId,
                                bool *changed = nullptr);

// 从 [Added Associations] 段移除 inode/directory 关联列表中的 desktopId。
QString removeDirectoryAssociation(const QString &content, const QString &desktopId,
                                   bool *changed = nullptr);

} // namespace domain
} // namespace miaolan
