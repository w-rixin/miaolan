# 变更记录

## 0.1.1 — 2026-12-15

- CI 修复：focal 容器补装 `ca-certificates`，解决 Actions checkout 时 git 证书校验失败（verify-x64 与 kylin-arm64-deb 均通过，ABI 闸门通过，产出 `miaolan_0.1.1_arm64.deb`）。

## 0.1.0 — 2026-12-15

M0 工程底座：

- CMake 工程与 `VERSION` 单一版本源（生成 `miaolan_version.h`，deb 版本由 CPack 继承）
- 主窗口框架：菜单 / 工具栏占位 / 双面板 `PaneWidget` 占位 / 状态栏；窗口几何持久化
- 组合根 `Application`：命令行参数、单实例（`QLocalServer`，二次启动转发路径）、配置目录
- `SettingsStore`：`~/.config/miaolan/settings.json` 原子写
- 文件日志：`~/.cache/miaolan/logs/miaolan.log` + stderr
- `Result<T>` 与 `PathUtils` 纯函数 + 单元测试（ctest）
- CI：x86_64 编译测试；麒麟 arm64（focal 容器）编译 + 测试 + ABI 闸门 + CPack deb
- 规范脚本：`check-source-limits.py`、`check-includes.py`、`bump-version.sh`、`check-kylin-abi.sh`
