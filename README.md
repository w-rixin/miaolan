# 秒览（miaolan）

银河麒麟桌面双栏文件管理器（对标 Directory Opus）。纯本地、离线可用。

- 技术栈：C++17 · Qt 5.12 Widgets · CMake · SQLite · libarchive
- 目标平台：银河麒麟 V10 SP1/SP3（x86_64、aarch64/飞腾/鲲鹏）
- 构建基线：Ubuntu 20.04（focal）容器，glibc 2.31 / OpenSSL 1.1.1 / Qt 5.12
- 界面基调：默认贴近 UKUI 原生（系统 palette、图标主题、紧凑行高）

## 当前状态

- **M0 工程底座**：CMake 工程 + VERSION 单一版本源 + 空窗口双栏框架 + 单实例 + 配置目录 + 文件日志 + CI（x86_64 编译测试 / 麒麟 arm64 deb + ABI 闸门）+ 规范检查（行数 / 分层依赖）。
- **M1–M5 已完成**：浏览内核、操作引擎（回收站/冲突/撤销/批量重命名/压缩包/图片转换/属性编辑）、快速检索（索引+inotify+内容检索+远程索引源）、主题外观/默认文件管理器/布局/快捷键/全局热键等。
- **M6 已完成**：双栏同步、远程连接（FTP / FTPS / SFTP / WebDAV，支持整目录递归传输、断点续传、进度、远程↔远程复制、远程面板标签、远程索引源自动刷新）。
- **后续增强**：远程整目录递归传输/断点续传/进度、WebDAV 协议与远程索引用时自动刷新、文本文件全文内容检索（可选开关）、快捷键方案预设（内置 + 另存 + 导入导出）、deb 打包元数据/维护脚本与麒麟安装验收文档。
- **效率增强**：任务队列面板（查看运行中与排队任务，暂停/继续/取消/全部取消）。

## 目录结构

```
src/main.cpp        仅入口（≤40 行）
src/app/            组合根：参数解析、单实例、服务装配、会话布局持久化
src/commands/       命令总线、面板/目录树/工作区控制器（UI 与服务的中间层）
src/domain/         纯数据与纯逻辑（FileEntry、TabState、LayoutConfig、NavigationHistory…）
src/infra/          基础设施（Logger、PathUtils、通配符/过滤、格式化）
src/platform/       Linux 平台封装（SingleInstance、InotifyWatcher）
src/services/       业务服务（filesystem 后台枚举、browse 收藏/排序过滤、settings）
src/ui/             界面组件（fileview、pane、tree、sidebar、quicksearch、mainwindow）
tests/unit/         单元测试（infra、browse；ctest）
scripts/            规范检查、版本递增、ABI 闸门、麒麟构建
packaging/kylin/    deb 桌面文件与图标
docs/               设计方案
```

依赖方向（`scripts/check-includes.py` 强制）：`ui → commands/domain/infra`，`commands → services/domain/infra`，`services → platform/domain/infra`，`app` 是唯一组合根；`ui` 内禁止 `QFile/QDir/QProcess` 等直接 IO。

## 构建

麒麟 V10 / Ubuntu 20.04 本机：

```bash
sudo apt install -y build-essential cmake pkg-config qtbase5-dev python3
bash scripts/build-kylin.sh        # 编译 + 测试 + CPack 产 deb
```

可选：启用 `QJSEngine` 脚本扩展（默认关闭，需要 `qtdeclarative5-dev`）：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMIAOLAN_ENABLE_SCRIPTING=ON
cmake --build build -j"$(nproc)"
```

脚本扩展评估与 API 说明见 `docs/脚本扩展评估.md`。

Windows 开发机只写代码：推送后由 GitHub Actions 在 focal 容器内完成编译、测试、ABI 校验与 deb 打包。

## 规范

- 版本唯一来源：根目录 `VERSION`；`bash scripts/bump-version.sh [增量]` 递增（patch 位按批次条目累加，满 10 进位）。
- 行数上限：普通源文件 ≤400、UI 组件 ≤300、`MainWindow` ≤250、`main.cpp` ≤40 —— `python3 scripts/check-source-limits.py`。
- `token.txt` 只在本机存放，已在 `.gitignore`，绝不入库。

## 文档

- `docs/设计方案.md`：完整设计方案（架构、模块、阶段计划、规范）
- `docs/脚本扩展评估.md`：脚本扩展（QJSEngine）评估结论、API 与限制
- `docs/麒麟安装与验收.md`：deb 安装/升级/卸载、依赖说明与麒麟真机验收清单
