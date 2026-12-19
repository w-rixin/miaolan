#pragma once

#include <QString>

namespace miaolan {
namespace platform {

// 默认文件管理器注册：按 XDG 规范覆盖所有优先级的 mimeapps.list，
// 包括桌面专属 ~/.config/ukui-mimeapps.list（UKUI 下优先于标准文件，是麒麟上最常被忽略的一项），
// 以及 ~/.config/mimeapps.list 与 ~/.local/share/applications/mimeapps.list。
// 每个文件同时写 [Default Applications] 与 [Added Associations] 的 inode/directory，
// 再调用 gio/xdg-mime 让 UKUI/Peony 与 GIO 立即采用新关联。
// 只改 inode/directory 键，其余段/行原样保留；可用「系统设置 → 默认应用」或 restoreDefault 还原。
class DefaultFileManager
{
public:
    // 本程序安装的桌面文件名。
    static QString desktopId();
    // 默认 mimeapps.list 路径（$XDG_CONFIG_HOME/mimeapps.list）。
    static QString filePath();
    // 桌面专属路径（$XDG_CONFIG_HOME/ukui-mimeapps.list）：UKUI 下优先级高于标准文件。
    static QString desktopFilePath();
    // 兼容路径：部分麒麟/Peony 镜像优先读 ~/.local/share/applications/mimeapps.list。
    static QString legacyFilePath();

    static bool isDefault(QString *error = nullptr);
    static bool setAsDefault(QString *error = nullptr);
    // 移除 inode/directory 注册，交回系统/其他文件管理器决定。
    static bool restoreDefault(QString *error = nullptr);

    // 指定 mimeapps.list 路径的版本（测试与自定义环境用）。
    static bool isDefaultInFile(const QString &path, QString *error = nullptr);
    static bool setDefaultInFile(const QString &path, bool enable, QString *error = nullptr);
};

} // namespace platform
} // namespace miaolan
