# 变更记录

## 0.3.4 — 2026-12-15

- 修正 `test_browse` 中 `parentPath("/home/")` 的错误期望（末尾斜杠与不带斜杠是同一目录，上一级应回到 `/`），并补充 `/home`、`/home/demo/` 用例

## 0.3.3 — 2026-12-15

- 兼容 Qt 5.12：UI 层补齐显式头文件（`QTableView` / `QListView` / `QKeySequence` / `QStyle` / `QAbstractItemView`），不再依赖高版本头文件的间接包含

## 0.3.2 — 2026-12-15

- 兼容 Qt 5.12：侧栏「视频」目录改用 `QStandardPaths::MoviesLocation`（`VideosLocation` 在该版本不存在）

## 0.3.1 — 2026-12-15

- 兼容 Qt 5.12：新增 `infra/Runnable.h`（`FunctionRunnable` / `runInPool`），替换 5.15 才有的 `QRunnable::create`，用于目录枚举与后台排序
- 修复 `Application` 析构：`~Application()` 改为在 `.cpp` 中定义，避免 `unique_ptr` 析构不完整类型 `Favorites` 等

## 0.3.0 — 2026-12-15

M1 浏览内核（19 项）：

- 双面板布局与单/双栏切换（`pane.toggle_dual`）；活动面板高亮与焦点联动
- 每面板多标签页：新建（继承视图设置）、激活、关闭、标签标题与完整路径提示
- 地址栏：面包屑路径（每段可点击）、双击空白或 `Ctrl+L` 进入路径编辑、星标收藏切换
- 导航：前进 / 后退 / 上一级 / 刷新，每标签独立历史栈（上限 100，纯逻辑 `NavigationHistory`）
- 目录树：懒加载子目录（异步枚举，过滤文件），单击导航
- 后台目录枚举：`DirectoryLoader` 线程池 `opendir/fstatat`，请求号防过期，UI 不阻塞
- 详细信息视图：名称/大小/类型/修改时间四列 + 主题图标（回退系统标准图标）
- 大图标视图：`QListView` IconMode，与详细信息共用模型
- 排序：列头点击按名称/大小/类型/修改时间升降序；目录始终优先
- 分组：按类型分组（文件夹/文档/图片/视频/音频/压缩包/其他），组头行自绘
- 列配置：表头右键显隐列、拖动列宽，随标签状态持久化
- 快速过滤：子串 / `* ?` 通配符 / `/正则/`，150ms 防抖，后台计算可见顺序
- 隐藏文件开关（`Ctrl+H`）
- 侧栏：收藏 / 常用目录 / 挂载设备；收藏写入 `favorites.json`，支持星标与右键移除
- 状态栏：条目计数、过滤后显示数、选中数、加载中与错误信息
- 会话布局恢复：窗口几何、分栏比例、双栏/活动面板、各面板标签与视图设置（`settings.json` schemaVersion 2）
- 当前目录 inotify 自动刷新（`InotifyWatcher`，200ms 防抖、溢出与目录删除/移动处理）
- 命令总线骨架：`CommandRegistry` + 内置 nav/view/pane 命令，菜单/工具栏/快捷键绑定命令 ID
- 快速检索占位页：`Ctrl+Shift+F` 进入，`Esc` 或按钮返回浏览页（M4 替换为秒索索引检索）

测试：新增 `test_browse` 覆盖历史栈、通配符/快速过滤、大小格式化、类型分类、排序/隐藏/过滤/分组、状态 JSON 往返。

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
