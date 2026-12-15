# 秒览（miaolan）

银河麒麟桌面双栏文件管理器（对标 Directory Opus）。纯本地、离线可用。

- 技术栈：C++17 · Qt 5.12 Widgets · CMake · SQLite · libarchive
- 目标平台：银河麒麟 V10 SP1/SP3（x86_64、aarch64/飞腾/鲲鹏）
- 构建基线：Ubuntu 20.04（focal）容器，glibc 2.31 / OpenSSL 1.1.1 / Qt 5.12
- 界面基调：默认贴近 UKUI 原生（系统 palette、图标主题、紧凑行高）

## 当前状态

- **M0 工程底座**：CMake 工程 + VERSION 单一版本源 + 空窗口双栏框架 + 单实例 + 配置目录 + 文件日志 + CI（x86_64 编译测试 / 麒麟 arm64 deb + ABI 闸门）+ 规范检查（行数 / 分层依赖）。
- M1 起：浏览内核（双栏多标签、目录树、文件列表视图…），详见设计方案。

## 目录结构

```
src/main.cpp        仅入口（≤40 行）
src/app/            组合根：参数解析、单实例、服务装配
src/domain/         纯数据与值类型（Result / 后续 FileEntry、TabState…）
src/infra/          基础设施（Logger、PathUtils）
src/platform/       Linux 平台封装（SingleInstance 等）
src/services/       业务服务（settings 等）
src/ui/             界面组件（mainwindow、pane…）
tests/unit/         单元测试（ctest）
scripts/            规范检查、版本递增、ABI 闸门、麒麟构建
packaging/kylin/    deb 桌面文件与图标
docs/               设计方案
```

依赖方向（`scripts/check-includes.py` 强制）：`ui → domain/infra`，`services → platform/domain/infra`，`app` 是唯一组合根；`ui` 内禁止 `QFile/QDir/QProcess` 等直接 IO。

## 构建

麒麟 V10 / Ubuntu 20.04 本机：

```bash
sudo apt install -y build-essential cmake pkg-config qtbase5-dev python3
bash scripts/build-kylin.sh        # 编译 + 测试 + CPack 产 deb
```

Windows 开发机只写代码：推送后由 GitHub Actions 在 focal 容器内完成编译、测试、ABI 校验与 deb 打包。

## 规范

- 版本唯一来源：根目录 `VERSION`；`bash scripts/bump-version.sh [增量]` 递增（patch 位按批次条目累加，满 10 进位）。
- 行数上限：普通源文件 ≤400、UI 组件 ≤300、`MainWindow` ≤250、`main.cpp` ≤40 —— `python3 scripts/check-source-limits.py`。
- `token.txt` 只在本机存放，已在 `.gitignore`，绝不入库。

## 文档

- `docs/设计方案.md`：完整设计方案（架构、模块、阶段计划、规范）
