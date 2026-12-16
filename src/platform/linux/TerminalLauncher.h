#pragma once

#include <QString>

namespace miaolan {
namespace platform {

// 终端启动器：探测系统可用终端模拟器，在指定目录打开命令终端。
class TerminalLauncher
{
public:
    // 依次探测 x-terminal-emulator / qterminal / gnome-terminal / mate-terminal /
    // konsole / xfce4-terminal / lxterminal / xterm，返回首个可执行文件路径。
    static QString terminalProgram();

    // 在 directory 打开终端；成功返回 true，失败时 error 给出原因。
    static bool open(const QString &directory, QString *error = nullptr);
};

} // namespace platform
} // namespace miaolan
