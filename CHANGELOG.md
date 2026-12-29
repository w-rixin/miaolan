# 变更记录

## 3.5.2 — 2026-12-29

两项设备与网络识别修复：

- **光驱内容可读取**：新增 `MountScanner` 统一解析 `/proc/mounts`、`QStorageInfo` 与
  gvfs 挂载点；光驱不再受「容量 > 0 / isReady」过滤（部分 iso9660/udf 卷报告 0 容量），
  并在检测到 `/sys/block/sr*` 有盘但未挂载时自动调用 `udisksctl` / `gio mount` 挂载。
  目录读取在非 UTF-8 locale 下增加 UTF-8 路径回退，避免中文挂载点打不开。
- **网络设备识别**：恢复侧栏「网络」分组，自动收录系统已挂载的 SMB/CIFS、NFS、
  WebDAV、FTP 等网络共享以及 gvfs 已连接位置；新增「添加网络位置…」入口，支持输入
  `smb://` / `ftp://` / `dav://` / `nfs://` 地址（含 `\\主机\共享` 写法）按需挂载。
  地址栏直接输入网络共享地址也会自动挂载并打开，不再被误拼上当前目录前缀。

## 3.5.0 — 2026-12-23

六项界面与识别改进（按用户反馈清单）：

- **FTP 网盘归入「设备」分组**：已配置的 FTP/FTPS/SFTP 连接不再单列「网络」分组，
  而是挂在侧栏「设备」末尾，与本地磁盘/光驱放在一起，点击直接打开。
- **修复麒麟"假盘"**：`PlacesProvider` 改为只收录真实块设备（sd/hd/vd/nvme/mmcblk/
  mapper/dm/sr），排除 loop、虚拟文件系统、系统保留挂载路径与零容量卷，并按
  device 去重（"/" 优先，其次短路径），同一块设备不再重复显示为多个盘。
- **地址栏路径行为修正**：编辑态下直接点文件夹切换目录时同步退出编辑并显示新路径，
  不再停留空白输入框；粘贴路径先剥离首尾引号与 `file://` 前缀，Linux 下识别到
  Windows 盘符路径时拒绝而非拼出错误前缀。路径归一化拆分到 `PaneControllerPath.cpp`。
- **修复预览时窗口超出屏幕**：主窗口初始尺寸按主屏可用区域钳制，`showEvent` 纠偏
  窗口位置/尺寸；预览面板分栏不再按固定 900 强设 sizes，最小宽度收敛到 180。
- **快速搜索空间重分配**：结果表名称列自适应拉伸，路径列固定 260 可拖动（不再
  Stretch 吃满宽度）；预览窗首次显示按实际宽度约占 30%（240~380），名称栏与预览
  都更舒展。
- **文件夹右键收藏**：右键单个文件夹新增「收藏此文件夹 / 取消收藏此文件夹」，
  与地址栏星标、侧栏收藏列表实时同步。

## 3.4.4 — 2026-12-20

- **修复设置加载提前返回**：`AppearanceController::load()` 在缺少 `appearance` 对象时提前 return，导致 `view`（密度/图标/字号/淡入）与 `session`（会话恢复）独立配置全部读不到——未设置过主题时字号等设置重启后丢失。改为外观块缺省时继续读取其他顶层对象。

## 3.4.3 — 2026-12-20

- **修复单测断言**：字号持久化用例将钳位边界测试与重载验证拆分为独立场景，避免连续 set 状态耦合；行高增长断言改用 14 磅（12 磅在标准档位下恰好等于基准行高 24px，不构成增长）。

## 3.4.2 — 2026-12-20

- **修复文件栏"展开后无法折叠"**：详情视图文件夹展开后再次点击三角不再收起，根因是模型重建子行时只查了子目录缓存 `m_children`、未检查 `m_expanded`，折叠后缓存仍在导致子行被重新加回。现在只有处于展开状态的文件夹才接上子行。
- **折叠图标与左侧边栏统一**：文件栏折叠三角由手绘三角形改为系统主题箭头 `QStyle::PE_IndicatorBranch`，与侧边栏 `QTreeWidget` 的展开箭头观感一致，并同步调整点击命中区域。
- **新增界面字号调节**：视图 → 行高与图标 →「界面字体」子菜单提供跟随系统 / 9 / 10 / 11 / 12 / 14 / 16 / 18 磅，应用到全局字体并持久化；命令面板/地址栏可用 `view.font.larger` / `view.font.smaller` / `view.font.reset`。
- **行高与字号同步**：详情视图行高改为按字号计算（96dpi 下 1pt≈4/3px + 内边距），以密度档位为下限，字号变大时行高同步增高避免文字裁切；标签栏固定高度改为最小高度，避免放大后裁切。

## 3.4.0 — 2026-12-19

- **修复编译错误**：内置编辑器用了 Qt 5.15+ 才有的 `QPlainTextEdit::isModified/setModified`，改用 `QPlainTextEdit::document()->isModified/setModified` 以兼容 Qt 5.12 严格编译。

## 3.3.9 — 2026-12-19

- **修复编译错误**：标签悬停预览与 F4 编辑对话框误将路径命名空间写成 `infra::path`（实际为 `miaolan::path`），且局部变量 `path` 遮蔽命名空间；改用完整限定 `miaolan::path::displayName`。Qt 5.12 严格编译下通过。

## 3.3.8 — 2026-12-19

功能与界面优化批次（7 项，按用户确认清单：剔除清单导出 CSV、图片/二进制对比、宏录制回放，新增文件夹折叠展开）：

- **文件列表文件夹内联折叠展开**：详情视图中文件夹左侧三角可展开/折叠，直接看到子文件夹与文件内容，无需双击进入；递归最大 4 层，按层级缩进绘制，拖放/右键/重命名/缩略图对展开子项同样有效。展开路径按相对路径写入标签状态，重启后恢复。新增 `commands::ExpansionController`（后台枚举子目录）+ `ui::FileListModelTree`（树形行构建），并拆分 PaneController/FileListModel 以满足行数闸门。
- **普通文本 F4 原地编辑**：选中 txt/md/脚本等纯文本按 F4 或右键「编辑」打开内置轻量编辑器，Ctrl+S 保存后原子回写并刷新面板；按扩展名白名单 + 内容二进制检测，沿用 UTF-8/GB18030 编码识别并保留 BOM。新增 `commands::TextEditController` + `ui::TextEditorDialog`。
- **颜色标签与星标筛选**：工具菜单「标注筛选…」可按星标/颜色/标签过滤当前列表，条件持久化到标签状态；与快速过滤、类型筛选叠加。新增 TabState 筛选字段、buildViewOrder 带元数据重载、PaneController 注入 MetadataController，`ui::MetadataFilterDialog`。
- **状态栏增强**：常驻显示当前可见项总大小（未选中时合计，选中时显示选中大小）、标注筛选中提示；保留显示/共/已选、磁盘可用量。状态栏逻辑拆到 `ui::PaneWidgetStatus.cpp`。
- **地址栏命令行**：地址栏输入以 `:` 开头的内容回车即执行命令 ID（与 Ctrl+Shift+P 命令面板互补：面板找命令、地址栏直接执行），其余按路径导航。
- **标签悬停预览**：鼠标悬停目录标签浮出富文本气泡，显示目录名、项目数与前 8 个文件项（远程/压缩包伪路径回退为路径文本）。新增 `commands::TabPreviewController`。
- **右键菜单自定义**：工具菜单「自定义右键菜单…」可勾选已注册命令附加到文件右键菜单，默认含「通过廉勤通发送」（改为数据驱动、可移除）；持久化到 settings.json 的 `contextMenu` 键。新增 `commands::ContextMenuController` + `ui::ContextMenuDialog`。

## 3.3.1 — 2026-12-19

- **再次修复默认文件管理器不生效**：根因是 UKUI 桌面专属的 `~/.config/ukui-mimeapps.list` 优先级高于标准 `~/.config/mimeapps.list`，其中 `inode/directory=peony-folder-handler.desktop` 把上次写入的标准文件盖回去了。现在按 XDG 优先级同时写三处（桌面专属 `ukui-mimeapps.list`、标准 `mimeapps.list`、`~/.local/share/applications/mimeapps.list`），每处都同时写 `[Default Applications]` 与 `[Added Associations]`；状态判断覆盖三处；写入失败时给出 `sudo chown -R $USER:$USER ~/.config` 的权限自救提示（麒麟上属主异常是常见失效原因）。新增对应单测。

## 3.3.0 — 2026-12-19

右键交互与系统集成批次（3 项）：

- **右键菜单首尾留白**：把 `QMenu` 上下内边距统一到主题样式（6px），移除三处局部 `QMenu` 覆盖样式；主菜单与「打开方式」「复制为」等子菜单首尾均不再贴边。
- **右键「通过廉勤通发送」**：选中本地文件或文件夹后可直接发送给廉勤通。新增 `commands::LanchatSendController`，复用廉勤通 `--send-to <路径...>` 协议；优先读取廉勤通生成的 `lanchat-send.desktop` 定位程序，回退 `/usr/bin/lanchat`、`/usr/local/bin/lanchat`、`/opt/lanchat/lanchat` 与 PATH；远程/压缩包伪路径会被过滤，未安装时给出明确提示。命令 ID `file.send_via_lanchat`。
- **修复默认文件管理器不生效**：不再只写 `~/.config/mimeapps.list`，同时写兼容路径 `~/.local/share/applications/mimeapps.list`，并调用 `gio mime inode/directory miaolan.desktop`、`xdg-mime default`、`update-desktop-database` 让 UKUI/Peony 立即采用新关联；状态判断同时检查两个文件和 GIO 实际默认值。

## 3.2.7 — 2026-12-19

- 修复 3.2.6 单测失败：`TextDiff` 的 LCS 回溯在替换行平局时先输出右侧差异，实际顺序为 `a, x, b, c`，与对照阅读期望的 `a, b, x, c` 不符；调整平局策略为「先左删、后右增」，差异统计不变。CI 双作业重新验证。

## 3.2.6 — 2026-12-19

- 修复 3.2.5 编译错误：`MainWindowExtras.cpp` 的标签跨栏落点判断直接调用了 `PaneWidget::isVisible/rect/mapFromGlobal`，但该文件只包含 `PaneWidget` 前向声明，Qt 5.12 下报不完整类型。补齐 `ui/pane/PaneWidget.h` 完整定义，功能不变。CI 双作业重新验证。

## 3.2.5 — 2026-12-19

- 修复 3.2.4 编译错误：`ColumnSettingsDialog` 的列上移/下移使用了 Qt 5.12 不支持的 `QVector<int>::swap(row, otherRow)` 元素交换重载；改为 `qSwap(m_order[row], m_order[otherRow])`，保持列顺序调整功能不变。CI 双作业重新验证。

## 3.2.4 — 2026-12-19

功能与界面优化批次（8 项，按收益/成本分三梯队）：

- **命令面板（Ctrl+Shift+P）**：新对话框按标题/命令 ID 模糊匹配全部命令，↑↓ 选择、回车执行，快速触达深层功能。
- **交换左右栏**：一键对调两栏的标签/路径状态（含活动标签），焦点跟随内容，便于对照浏览；命令 `view.swap_panes`（Ctrl+Shift+L）。
- **自定义列（列顺序）**：详情视图表头可拖动排序，新增「列设置…」对话框集中调整列顺序与显隐；列顺序按标签持久化，旧配置回退默认顺序。
- **回收站管理**：新增「工具 → 回收站」，列出已删除项目，支持还原、永久删除与清空；底层补齐 freedesktop 回收站的项目枚举与永久删除。
- **文件对比**：新增「工具 → 文件对比」，选两个文本文件逐行比较（LCS 算法），差异行着色并显示命中统计；支持 UTF-8/GB18030，二进制文件给出明确提示。
- **大图标缩略图接入**：图片文件在大图标/详情视图显示真实缩略图，复用 freedesktop 磁盘缓存，首次生成后命中缓存；由组合根注入回调，UI 层不直接依赖 services。
- **标签跨栏拖动**：把标签拖到另一栏即可在该栏新标签中打开对应路径。
- **大图标尺寸预设**：「视图 → 行高与图标 → 大图标尺寸」新增迷你/标准/大三档（32/48/72px）。

配套：新增 `test_extras` 单测覆盖 diff 算法、列顺序持久化与文本读取；更新设计/验收文档。

## 3.1.6 — 2026-12-18

- 按用户要求移除局域网快传功能：删除发现/协议/传输服务、命令控制器、传输视图与「发送到」「传输面板」「局域网快传设置」入口，移除 Ctrl+4、UDP 28716/TCP 28715 相关命令与视图模式，删除 `test_lan` 与快传设计/验收文档。文件浏览、文件操作、检索、远程面板、同步等既有功能不受影响。

## 3.1.5 — 2026-12-18

局域网快传：每台设备可自定义用户名，对方直接看到姓名（4 项功能/修复）。

- **新增本机用户名**：设置页新增「本机用户名（对方看到）」，与设备昵称分离并持久化到 `lan.userName`；原「本机昵称」改为「设备昵称（未设用户名时显示）」，主机名仍作为默认值。
- **修复名称修改不实时生效**：原改昵称只写设置、发现服务内部名称仍是旧值（重启才发现）；现新增 `LanDiscovery::setIdentity`，改用户名/昵称后立即广播并覆盖后续心跳，同时同步到新建发送会话，不再重启发现服务。
- **设备列表优先显示用户名**：传输视图在线设备列优先显示对方自定义用户名，清空时回退设备昵称；悬浮提示给出用户名/设备昵称/主机名/IP，便于确认对方身份。
- **发送身份统一**：发现报文 JSON 新增可选 `user` 字段（旧版本无此字段时按昵称兼容），发送 Offer 与接收通知统一使用对方用户名，任务列表与通知不再只显示主机名。

配套：`test_lan` 新增用户名 JSON 往返、展示优先级与持久化用例；设计/验收文档同步更新。

## 3.1.1 — 2026-12-18

- 修复传输任务列表文字占位符错误：布局重构时把 `tr("%1 → %2 ...")` 误写为从 `%2` 起始，导致 `QString::arg` 无法替换、条目显示为原始占位符；已改回 `%1` 起始并正确转义百分号。

## 3.1.0 — 2026-12-18

传输视图交互修复与布局重构（3 项）。

- **修复视图模式按钮不实时切换**：点「详细/大图标/分栏/传输」只高亮按钮、页面不切换，须再点侧边栏切目录才生效。根因是 `setViewMode` 只发 `viewStateChanged`，而真正切换页面依赖 `viewChanged` 触发的 `refreshView`。现改为 `refreshViewState` 同步调用 `FileView::setViewMode`，点按钮即时生效。
- **传输视图布局重构（方案B）**：由单栏垂直三段改为「左侧设备列（约160px，同主侧边栏宽）+ 右侧上下分区（上=发送区拖入/发送按钮/发送任务，下=接收任务）」。发送/接收任务拆为两个列表，各有完整高度；接收完成条目仍可拖入另一栏归档；右键菜单按来源列表区分，支持取消/重试/打开/定位。
- **传输模式隐藏标签栏**：Transfer 视图下隐藏该栏顶部标签栏及分隔线（多标签对传输无意义），保留 PaneWidget 焦点框与左右栏拖放联动；切回其他视图自动恢复标签栏。

## 3.0.7 — 2026-12-18

局域网快传 M4：安全加固与验收（4 项功能/修复 + 2 项文档/测试）。

- **恶意 relPath 拒绝**：新增 `isUnsafeLanRelPath`，接收端拒绝含 `..`、绝对路径、盘符、NUL 的 Offer，不再静默改写；通过 `Ack(false, why)` 回传拒绝原因，发送端据此终止并提示真实原因。
- **落盘越界防护**：新增 `isLanPathInsideInbox`，落盘前校验目标严格位于接收箱内且路径链无符号链接，防止预置符号链接逃逸写箱外。
- **符号链接不跟随**：`flattenLanPaths` 跳过顶层及目录内符号链接，不再跟随读取链接目标内容。
- **单测补齐**：新增 3 个安全用例（恶意路径拒绝、接收箱越界/符号链接逃逸、符号链接不跟随且真实文件仍发送）。
- **文档**：`docs/麒麟安装与验收.md` 增加防火墙端口放行（UDP 28716 / TCP 28715，与内网通 51000/51001 共存）、M4 验收清单、信任边界与 AP 隔离说明。

## 3.0.1 — 2026-12-18

- 修复 3.0.0 单测编译错误：`test_lan.cpp` 中 `parent(...)` 被解析为 `QObject::parent()` 成员（无匹配参数），改为完整限定 `miaolan::path::parent(...)`。

## 3.0.0 — 2026-12-18

- 修复 2.9.9 编译错误：`LanInboxList::startDrag` 中局部变量 `data` 与 `QListWidget::data()` 成员冲突触发 `-Wshadow`（`-Werror`）；改名为 `mime`。按项目版本规则 patch 满 10 进位，2.9.9 +1 → 3.0.0。

## 2.9.9 — 2026-12-18

- 修复 2.9.8 编译错误：Qt 5.12 下 `QListWidget::mimeData(items)` 与 `supportedDragActions()` 均非虚函数，不能标 `override`；改为重写虚函数 `startDrag()`，在拖动接收完成条目时手动构造带本地文件 URL 的 `QMimeData` 并启动 `QDrag`。

## 2.9.8 — 2026-12-18

- 局域网快传 M3（7 项）：右键文件菜单新增「发送到 →」子菜单，动态列出在线设备，点选即把当前选中项入队发送；无在线设备时给出占位项并可跳到传输视图。
- 实时进度：传输条目显示速度与剩余秒数（按进度采样单调时钟计算）；接收完成条目支持右键「打开」「打开所在文件夹」，失败条目支持「重试」、进行中支持「取消」。
- 反向归档：传输列表的接收完成条目可拖出为本地文件 URL，拖进另一栏文件视图即复制归档（复用现有拖放落盘逻辑）。
- 通知：收到文件时按设置弹 Toast；新增 `LanSettingsDialog`（工具菜单「局域网快传设置…」），可改昵称、接收目录、通知开关、并发数、发现/传输端口并持久化；沿用「自动落盘、无需配对」，不提供无实际动作的开关。
- 命令注册：`lan.open_inbox` 打开接收箱、`lan.cancel_transfer` 取消全部传输；新增 `path::parent` 纯字符串父目录工具与相应单测。

## 2.9.1 — 2026-12-17

- 修复 2.9.0 目录传输落盘问题：接收端按 `relPath` 重建子目录时只建了接收箱根目录，导致含子目录的文件在写 `.part` 时因父目录不存在而失败；现落盘前先 `mkpath` 目标文件的父目录。

## 2.9.0 — 2026-12-17

- 局域网快传 M2（多文件/目录/断点续传，8 项）：新增 LanPathList 路径展开服务——把选中的目录递归 flatten 为文件清单（`relPath` 保留子目录结构，跳过符号链接、净化 `..`/盘符），接收端据此重建目录；同名文件自动加序号后缀且不覆盖。
- 断点续传：接收端每块落盘即写 `<目标>.part` 与 `.part.meta`（逻辑键=relPath+大小），断线后保留；重连时扫描基址与改名候选找回续传点，回传字节偏移，发送端从偏移续发，进度按续传后字节计。发送失败自动重连最多 3 次（间隔 1.2s），无网络时不误启动新队列。
- 并发限额：发送端维护待发队列，`maxConcurrent`（1–8，默认 2）随设置持久化，任务入队即显示「等待中」并分配稳定任务 ID；取消/停止时清空队列并使已排队的续传回调失效。
- 修复：`nextLanTaskId` 声明在头文件却定义于匿名命名空间导致的链接错误；`cancelAll` 在清队列前取消会话可能触发 `pumpQueue` 重新启动任务；续传改名场景（目标已存在时）元数据写在 `文件 (1).meta` 却只探测基址导致无法续传。
- 单测补齐：`test_lan` 新增路径净化、续传键/Ack 偏移帧、目录 flatten、续传候选枚举、任务 ID 单调等用例。

## 2.8.2 — 2026-12-17

- 修复 2.8.1 编译错误：PaneWidget.h 的 setupLanButton 用内联 `class QButtonGroup` 前向声明，被误解析进 `miaolan::ui` 命名空间，与全局 `QButtonGroup` 冲突；改为在全局命名空间前置声明并去掉参数内联 class。

## 2.8.1 — 2026-12-17

- 修复 2.8.0 编译错误：LanPane.cpp 实例化 QLabel 但未显式 include（Qt 5.12 静态编译要求每个 cpp 自含所用类型），补 `<QLabel>`。

## 2.8.0 — 2026-12-17

- 修复 2.7.9 编译错误：LanTransferManager 连接失败时误调了 LanTransferSession 的私有 `fail()`；改为由 session 的 socket error/disconnected 信号统一驱动失败流程，删除冗余的即时状态检查。

## 2.7.9 — 2026-12-17

- 局域网快传 M1（5 项）：新增局域网设备自动发现（UDP 广播心跳、来源 IP 记录、离线超时）、单文件直传（TCP 长度前缀帧 + 64KB 分块 + CRC32 校验 + .part 原子落盘 + 同名去重）、传输视图（每栏第 4 视图，Ctrl+4 切换）、三段式传输面板（在线设备 / 拖发送区 / 接收箱）与发送通知。
- 局域网即信任边界：发现即可发送，无 PIN、无配对、无信任审批；收到文件默认自动落盘到「秒览接收」目录并可一键打开。设备 ID 仅用于去重标识，昵称可改并随心跳广播。
- 端口 UDP 28716 / TCP 28715，与内网通（51001/51000、帧 magic LX）完全错开可共存；设备间以 magic MLN1 帧互认，不串台。
- 新增 domain/LanModels、services/lan（发现/协议/传输管理/会话）、commands/LanController、ui/lan（传输面板/拖放靶）分层模块；帧协议与设备 JSON 单测覆盖。

## 2.7.4 — 2026-12-17

- 修复 2.7.3 单测断言：压缩包条目路径会去掉尾部斜杠，「新建目录/更深」断言改用无斜杠形式。

## 2.7.3 — 2026-12-17

- 压缩包内原地编辑（5 项）：在压缩包浏览页可直接新建文件夹、新建文件/文档、重命名、删除、导入本地文件，改动自动写回原压缩包。
- 事务式安全回写：采用「解压到临时目录 → 应用编辑 → 同格式重打包 → 原子替换原包」流程，任一环节失败或取消均回滚，原压缩包保持不变；支持 zip / 7z / tar.gz / tar，rar/iso 等只读格式给出明确提示。
- 操作入口：包内右键菜单（查看/重命名/删除/新建/导入/剪贴板导入）、文件菜单「导入文件到压缩包…」，以及从外部拖入文件/文件夹（本地文件直接导入）；编辑复用统一操作队列，带进度与错误提示，完成后自动刷新面板。
- 接入后台操作引擎新增 ArchiveEdit 任务类型，进入任务队列与操作历史，可查看进度、暂停与取消。

## 2.6.8 — 2026-12-17

- 修复 2.6.7 编译错误：`FileViewInteraction.cpp` 调用 `m_miller->setRootPath()` 缺少 `MillerView.h` 显式包含。

## 2.6.7 — 2026-12-17

- 修复 2.6.6 编译错误：`WorkspaceControllerColumns.cpp` 使用 `QDateTime::toSecsSinceEpoch()` 缺少 `<QDateTime>` 显式包含。

## 2.6.6 — 2026-12-17

- 新增分栏视图（Miller columns）：第三档视图模式（Ctrl+3 / 视图菜单 / 状态行「分栏」按钮），一列列向右逐级展开子目录；单击目录展开下一级、双击目录进入、单击文件打开，支持本地目录与压缩包内浏览，横向滚动容纳深层路径。
- 视图模式纳入标签页会话持久化（详细信息/大图标/分栏三档），越界值钳制回详细信息。

## 2.6.5 — 2026-12-17

- 修复 2.6.3 两处编译错误：`FileViewAppearance.cpp` 误用受保护的 `scheduleDelayedItemsLayout()`（改为依赖 setGridSize 自动布局）；`FileViewFade.cpp` 中 `QPropertyAnimation` 属性名用 `QStringLiteral` 无法匹配 `QByteArray`（改用 `QByteArrayLiteral`）

## 2.6.3 — 2026-12-17

- C 批界面优化（5 项）
  - 列表斑马纹与圆角悬停选中底：详情视图委托自绘圆角背景（交替行底色、半透明悬停高亮、选中高亮），内容仍交给基类绘制以保留文件颜色标注；大图标视图原有圆角底保持一致；详情视口启用 hover 事件以触发悬停效果
  - 空文件夹空状态引导：目录无可见条目时覆盖层显示线条文件夹图标与「此文件夹为空」提示，点击穿透到下方视图，随视图缩放自动居中
  - 右键菜单图标统一线条风：新增集中式命令图标映射 `MenuIcons`，用 freedesktop 标准主题图标（UKUI 下为线条风）统一文件右键菜单各动作及终端、标注按钮，主题缺图标时安全降级为空
  - 行高密度档位与 Ctrl+滚轮图标大小：视图菜单新增「行高与图标」子菜单（紧凑/标准/宽松三档 + 恢复默认图标大小），设置持久化到 `settings.json`；档位联动详情行高与大图标边长；大图标视图 Ctrl+滚轮逐档放大/缩小图标边长（20–128px）
  - 目录切换淡入与防闪烁：目录路径变化时播放 140ms 淡入过渡（纯色遮罩 + 透明度动画），子菜单可关闭以照顾低配机器；设置一并持久化

## 2.5.8 — 2026-12-17

- 修复 2.5.7 编译错误：PreviewPdf.cpp 中 `QStringList` 初始化列表与表达式混合导致 Qt 5.12 下重载歧义，改为 `<<` 逐个追加

## 2.5.7 — 2026-12-17

- 修复 2.5.6 编译错误：QuickSearchController.cpp 调用 `splitSearchNeedles`/`normalizeQuery` 未加 `services::` 命名空间限定

## 2.5.6 — 2026-12-17

- 三项交互与预览改进
  - 双栏焦点栏区分与侧栏联动：`MainWindow` 安装全局鼠标按下过滤器，点击左栏/右栏任意位置（含列表视口、地址栏、标签栏、预览区）立即切换焦点栏，弥补 `focusChanged` 不覆盖不可聚焦视口的问题；焦点栏用主题高亮色的加粗边框标识，非焦点栏用分隔线色；单栏模式沿用 `setActivePane` 拒绝右栏的约束，始终只有单栏焦点。点击左侧收藏栏条目时，按当前焦点栏打开路径，不再固定左栏
  - PDF 预览提速与按需多页：`PreviewPdf` 改为单次进程批量渲染页区间（pdftoppm/mutool/gs 均一次调用渲染整批），DPI 110→96，超时放宽至 30 秒；首批渲染 6 页，超出时预览区显示「加载更多」按钮，点击请求下一批 8 页并追加到已渲染页，支持逐段查看长文档；`PreviewData` 新增 `appendPages`，`PreviewService/PreviewController/QuickSearchController` 增加区间请求链路，浏览页与检索页预览均可加载更多
  - 检索预览关键字高亮：搜索词按检索式切分后随预览请求下发，`PreviewData` 新增 `highlightTerms`；文本预览用浅黄底纹标识所有命中，并提供「◀/▶」按钮与「n / N」计数在多个匹配间依次切换，当前匹配用深黄底 + 描边 + 加粗突出

## 2.5.3 — 2026-12-17

- B 批收尾：预览增强
  - PDF 多页预览与翻页缩放：`PreviewData` 增加 `pages`（多页图片）与 `totalPages`（实际页数）字段；`makePdfPreview` 一次渲染前 5 页（pdftoppm/mutool/gs 三种工具逐页渲染），超长文档标注「共 N 页，已加载前 M 页」；`PreviewPanel` 图片页改为可滚动视图，新增上一页/下一页/页码、缩小/放大/适应按钮，支持 Ctrl+滚轮缩放（放大时出现滚动条）
  - CSV/TSV 表格预览：按分隔符拆列、计算列宽对齐为等宽文本，保留行列数提示；Markdown 预览：去除标题 #、列表、粗体、行内代码与链接标记后显示正文；均沿用文本编码自动识别（UTF-8/GB18030）

## 2.5.2 — 2026-12-17

- 修复 2.5.1 编译错误：AppearanceController.cpp 重复定义已在头文件内联的 `restoreSession()`，删除 cpp 中的重复定义

## 2.5.1 — 2026-12-17

- B 批续（2 项：会话恢复开关、双栏联动浏览）
  - 会话恢复开关：`AppearanceController` 增加 `restoreSession()`/`setRestoreSession()`（独立 `session.restore` 键，默认开启）；`Application` 关闭时不再载入上次的标签/路径/分栏与窗口几何；视图菜单新增可勾选命令 `app.restore_session`「启动时恢复上次会话」，状态实时同步
  - 双栏联动浏览：`WorkspaceController` 增加 `linkBrowse()`/`setLinkBrowse()` 与 `syncLinkedBrowse()`——一栏进入本地目录时，若另一栏当前目录下存在同名子目录则自动跟随进入（远程标签不联动，`m_linking` 防止递归）；视图菜单新增可勾选命令 `view.link_browse`「双栏联动浏览」

## 2.4.9 — 2026-12-17

- 修复 2.4.8 编译错误：CompressDialog.cpp 使用 `QPushButton` 未包含 `<QPushButton>`；OperationHistoryDialog.cpp 补 `<QTableWidgetItem>` include

## 2.4.8 — 2026-12-17

- B 批续（2 项：压缩对话框增强、操作历史）
  - 压缩对话框增强：`ArchiveWriter` 新增 7z 写入（按格式名选择 libarchive writer）、压缩级别 0-9（compression-level 选项）、ZIP 密码（ZipCrypto，仅 zip 生效）；新增 `CompressDialog`（格式 zip/7z/tar.gz/tar、级别五档、密码仅 zip 可填、显示密码）；命令 `file.compress`「压缩…」加入文件菜单压缩子菜单与选中右键菜单，保留原「压缩为 ZIP/tar.gz」快捷项
  - 操作历史：`domain::OperationRecord`（时间/描述/成功或取消/错误/原始任务参数），`OperationEngine` 完成即记录（最近 100 条，Undo 不可重试）、新增 history()/retry(index)/clearHistory()/historyChanged() 信号；`FileActions` 转发 operationHistory()/retryOperation()/clearOperationHistory()；新增 `OperationHistoryDialog`（表格列出时间/操作/结果/说明，重试所选、清空记录）；命令 `app.operation_history`「操作历史…」加入工具菜单

## 2.4.6 — 2026-12-17

- 修复 2.4.5 编译错误：FileListModelMeta.cpp 使用 `domain::Column::Size` 未包含 `domain/ViewTypes.h`，补 include

## 2.4.5 — 2026-12-17

- 修复 2.4.4 编译错误（ChecksumDialog.cpp）：移除残留的 `QFileInfo` 局部变量（UI 层禁止直接 IO）；`FileActions::checksums` 调用补齐 checks 参数（4 参数）

## 2.4.4 — 2026-12-17

- 效率与观感增强批次 B（4 项：文件夹大小、文件摘要、快速筛选增强、地址栏补全）
  - 文件夹大小后台统计：新增 `services/filesystem/DirectorySizeCounter`（线程池递归遍历，最多 20 万个文件，防过长占用），`PaneController::requestFolderSizes` 在本地目录加载完成后按条目名逐个统计（最多 200 个、可跨目录切换自动清理缓存），`folderSizeReady` 信号回填列表大小列与状态行；状态行选中文件夹时显示其统计大小（与文件合计相加）
  - 文件摘要（校验和）：新增 `infra/Checksum`（MD5/SHA1/SHA256 分块计算，比对同目录 .md5/.sha1/.sha256/.md5sum 等校验文件），`FileActions::checksums` 命令层包装（只读拒绝压缩包内项目）；新增 `ChecksumDialog`（显示三种摘要、复制全部/单项、重新计算、Sidecar 比对结果）；命令 `file.checksum` 加入文件菜单与选中右键菜单（仅单个文件时启用）
  - 快速筛选增强：`infra::matchesNameFilter` 支持空格分隔多个关键词（"与"关系，英文/中文引号内空白保留整体），单条件仍兼容子串、`* ?` 通配符与 `/正则/`；新增命令 `edit.focus_filter`（Ctrl+F）聚焦当前面板过滤框，加入查找菜单；过滤框占位提示更新为多词说明
  - 地址栏路径补全：编辑态挂接 `QCompleter`（包含匹配、大小写不敏感），候选为最近访问路径 + 当前目录直接子目录绝对路径（`AddressBarCompletion.cpp`），切换目录时随 `refreshAddress` 更新

## 2.4.0 — 2026-12-17

- 效率增强批次（9 项：终端、内联重命名、复制为、历史与侧键、选择同类、标签页、轻提示、状态行信息、终端按钮）
  - 在终端中打开：新增 `platform/linux/TerminalLauncher`（依次探测 x-terminal-emulator / qterminal / gnome-terminal / mate-terminal / konsole / xfce4-terminal / lxterminal / xterm，按终端传入工作目录参数）；空白处右键「在此打开终端」（当前目录）、文件夹右键「在终端中打开」（该文件夹，仅全选文件夹时启用）、文件右键「在所在文件夹打开终端」；文件菜单与工具栏同步提供「在此打开终端」（压缩包内浏览时打开压缩包所在目录）
  - 工具栏新增终端按钮：标题栏右上角按钮组加入 `:/icons/terminal.svg` 图标按钮；工具栏自定义默认项加入 `tools.open_terminal`（默认 11 项，`test_customize` 断言同步）
  - 列表内联重命名：F2 直接在文件列表（详细信息 / 大图标）内编辑名称，默认只选中主文件名（不含扩展名），回车提交、Esc 取消；`FileListModel` 名称列可编辑（`EditRole` 返回纯名称、`setData` 发出 `renameRequested` 交由 `FileActions::renamePath` 排队执行）；大图标委托编辑框定位在图标下方文本区
  - 「复制为」子菜单（编辑菜单 + 右键菜单）：复制完整路径（`Ctrl+Shift+C`）、文件名、名称（不含扩展名）、所在文件夹路径（`FileActions::copyPathsText` 等，每行一项写入系统剪贴板）
  - 历史下拉与鼠标侧键：后退/前进按钮右键弹出历史路径列表直接跳转（`AddressBar::setHistoryPaths`）；鼠标侧键（后退/前进）在文件视图内触发后退/前进
  - 选择同类项：`PaneController::selectSameType`（以第一个选中项为准扩选同扩展名文件，选中文件夹时扩选所有文件夹），编辑菜单与右键菜单提供入口
  - 标签页增强：标签拖拽左右排序（`PaneTabBar::tabReorderRequested` → `PaneController::moveTab`，不触发标签激活切换）、双击标签栏空白新建标签、标签右键菜单（复制标签路径、在另一栏打开、新建标签页、关闭此标签/其他/右侧标签）
  - 操作完成轻提示：新增 `ui/widgets/ToastWidget`（底部居中圆角深色提示条，2.6 秒后淡出，鼠标穿透），监听操作任务开始/结束，成功显示「<操作描述> · 完成」、失败显示错误原因
  - 状态行信息增强：显示已选文件大小合计（`（12.4 MB）`）与当前分区可用空间（` · 可用 45.0 GB`，本地目录有效，远程与压缩包内不显示）
  - 右键某面板时先激活该面板，确保上下文命令作用于被右键的面板

## 2.3.1 — 2026-12-17

- 大图标模式长文件名只显示一两个字的修复
  - 新增 `ui/fileview/IconGridDelegate` 自绘委托：固定网格 104×100，图标居中，文件名按可用宽度逐字符换行、最多两行居中显示，超长时末行尾部省略（不再受 `QListView` IconMode 默认按图标宽度约束文字宽度的影响）
  - 选中/悬停改用主题 `Highlight` 色圆角底（悬停为半透明），居中白字；自定义文件名颜色、星级后缀与标注样式保持生效
  - `FileView` 大图标视图改用 `IconGridDelegate`（去掉 `wordWrap`、`spacing`、`textElideMode` 的默认排版配置）

## 2.3.0 — 2026-12-16

- 测试修复（配置快照断言）：`test_customize` 不可写配置回退场景中持久化工具栏项数断言 11→10

## 2.2.9 — 2026-12-16

- 测试修复（工具栏断言统一）：`test_customize` 其余默认工具栏项数断言按移除目录树按钮后的数量同步（新增后 13→12、重置/异常回退 11→10）

## 2.2.7 — 2026-12-16

- 测试修复（补齐）：`test_customize` 两处默认工具栏项数断言 11 → 10（2.2.6 提交仅包含版本号）

## 2.2.5 — 2026-12-16

- 真机反馈修正（取消目录树、侧栏收藏可展开、菜单栏助记符显示）
  - 取消共享目录树与「显示目录树」功能：移除标题栏/视图菜单/面板状态行的目录树开关、`view.toggle_tree` 命令与默认工具栏项；侧栏保持整列快捷位置，双栏浏览区恢复简洁布局
  - 侧栏收藏/常用文件夹支持逐级折叠展开：每个文件夹节点带展开箭头，首次展开时按需加载子文件夹（`WorkspaceController::subdirectories`，排序、上限 300 条），可继续展开子目录并单击导航；分组标题默认展开、子文件夹默认折叠
  - 标题栏平铺菜单补齐括号助记键显示（`文件(F) 编辑(E) 导航(N) 视图(V) 查找(S) 工具(T) 帮助(H)`），与常见桌面菜单栏一致
  - 工具栏默认项移除目录树按钮

## 2.2.2 — 2026-12-16

- 构建修复：`TitleBar.h` 将 `FlatMenuBar` 前向声明移入 `miaolan::ui` 命名空间

## 2.2.1 — 2026-12-16

- 构建修复：`MainWindowTools.cpp` 补 `ui/mainwindow/FlatMenuBar.h`（调用 `FlatMenuBar::addMenu` 需完整类型）

## 2.2.0 — 2026-12-16

- 真机反馈修正（侧栏布局、边界线颜色、菜单平铺）
  - 左侧边栏恢复为整列快捷位置（收藏/归档/常用/主目录/桌面/文档/下载/图片/音乐/视频），不再被压缩到上半截；共享目录树改为侧栏右侧独立可折叠列，占满高度并随活动面板路径展开定位
  - 边界线与分隔线改用「窗口底色混入 10% 前景色」的浅灰（`ui/UiMetrics.h separatorColor`），替换过黑的主题 Mid 色；标题栏底边、标签栏/地址栏/视图行分隔线、面板外框与分隔手柄统一变浅
  - 标题栏菜单改为自绘平铺菜单栏 `FlatMenuBar`：文件、编辑、导航、视图、查找、工具、帮助以扁平文字按钮并排显示，点击直接弹出对应菜单（不再折叠为单个图标）
  - 自定义主题样式补充平铺菜单按钮悬停/展开状态

## 2.1.7 — 2026-12-16

- 构建修复：`MainWindowCustomize.cpp` 补 `commands/WorkspaceController.h`（标题栏快捷图标按钮调用 `executeCommand`）

## 2.1.6 — 2026-12-16

- 构建修复：`DesktopLauncherAssoc.cpp` 兼容 Qt 5.12（`QMimeType::allAncestors()` 返回 `QStringList` 而非 `QList<QMimeType>`）；标题栏缩放手柄在窗口尺寸变化时保持在最上层

## 2.1.5 — 2026-12-16

- 真机反馈集中修复（界面布局、右键菜单、新建文档、压缩刻录、系统打开方式）
  - 自绘标题栏 `ui/mainwindow/TitleBar`：菜单栏居左，右侧快捷区（快速检索/双栏/目录树/隐藏文件/详细信息/大图标/预览窗口）与最小化/最大化/关闭按钮在同一行，底部分隔线；支持无边框拖动、双击最大化与右下角缩放手柄；工具栏与菜单栏改接 `m_menuBar`
  - 新标签页「+」按钮改用 `PaneTabBar` 紧跟最后一个标签之后，不再贴最右侧
  - 侧栏改为「快捷位置 + 共享目录树」单栏：一棵目录树服务左右两个面板，焦点所在面板的路径自动展开并定位（`FolderTreeModel::indexForPath` / `FolderTreeWidget::setCurrentPath` 懒加载定位）；移除每面板独立目录树
  - 右键菜单区分选中对象与空白区域并整体紧凑化：选中菜单只含对象操作（打开/打开方式/剪切/复制/重命名/解压/压缩/刻录/删除/属性/标注与外观）；空白菜单含新建子菜单、粘贴、撤销、全选/反选/刷新
  - 新建文档支持多种格式：文本文档（.txt）、Markdown（.md）、Word（.docx）、Excel（.xlsx）、PowerPoint（.pptx），`services/operations/DocumentTemplate` 生成最小有效模板（OOXML 为内存 ZIP），`OperationEngine::createFile` 支持写入初始内容
  - 新增压缩功能：`services/filesystem/ArchiveWriter`（libarchive 打包 zip / tar.gz），选中项目右键「压缩」或文件菜单「压缩」，自动唯一命名并显示进度可取消
  - 新增刻录 / ISO 镜像：`platform/linux/DiscBurner` 探测 `/dev/sr*` 与 xorriso/genisoimage/mkisofs，`ui/dialogs/BurnDialog` 支持制作 ISO 镜像或直接刻录光盘
  - 打开方式继承系统关联：`DesktopLauncher::applicationsFor` 解析 `mimeapps.list` / `mimeinfo.cache` / `defaults.list`，按 MIME 关联排序并在右键「打开方式」子菜单与 `OpenWithDialog` 中标注「系统默认」「系统推荐」
  - 地址栏新增最近访问下拉：`WorkspaceController::noteVisitedPath/recentPaths` 记录最近 10 个访问地址，`AddressBar` 下拉按钮一键切换
  - 地址栏导航图标与视图切换（详细信息/大图标）改用自制黑色线条 SVG 图标（`resources/icons/*.svg`）
  - 预览窗口按钮改为文字「预览窗口」；打开预览时默认占面板内容区一半宽度
  - 分区边界线：标签栏/地址栏/视图工具行下方与预览分隔条、外层面板分隔条统一 1–2px 主题分隔线
  - 文件标注与外观：`MetadataStore` schema v2 新增 `icon` 列（自动迁移）与 `MetadataController::iconKeys`，`MetadataDialog` 可选择文件夹图标，文件列表优先显示自定义文件夹图标
  - 单元测试：`test_archive` 新增压缩与文档模板有效性用例；`test_metadata` 覆盖图标字段持久化与非法值清理

## 2.0.2 — 2026-12-16

- 旧版 Word（.doc）内置预览，无需安装 antiword
  - 新增 `services/preview/CompoundFile`（OLE2 复合文档只读解析：FAT/DIFAT/迷你流/目录流）
  - 新增 `services/preview/WordDocText`（解析 FIB/CLX 文本分片，支持 UTF-16 与压缩 cp1252 文本、过滤域代码、控制符转换行）
  - `legacyOfficePreview` 对 `.doc` 优先走内置解析，失败时再回退 antiword/catdoc
  - `test_preview` 新增 `legacyDocPreview`（合成复合文档 + WordDocument/1Table 流验证正文提取）
- PDF 预览增强：优先渲染首页为图片（依次尝试 `pdftoppm` / `mutool` / `gs`，显示「仅预览第 1 页（共 N 页）」），无渲染器时回退 `pdftotext` / `mutool draw -F txt` 文本预览；新增 `services/preview/PreviewPdf.cpp`
- 顶部菜单栏右侧按钮组增加「预览面板」图标按钮（主题图标 `document-preview`，缺失回退标准图标），与视图菜单中的开关状态同步

## 1.9.9 — 2026-12-16

- 构建修复：`DirectoryLoader.cpp` 补 `<unistd.h>`（`::close` 声明），恢复 x86_64 与 arm64 编译

## 1.9.8 — 2026-12-16

- 真机试用反馈集中修复（顶部界面重排与稳定性）
  - 顶部菜单栏与工具栏合并为一栏：去掉独立工具栏，第一项「文件」前显示秒览图标；「快速检索 / 双栏模式 / 显示目录树 / 显示隐藏文件」移到菜单栏右侧（`MainWindow::registerMenuBarCorner`，图标资源 `resources.qrc`）
  - 去掉与页面内重复的工具栏按钮（后退/前进/上一级/刷新/新标签页）；移除工具菜单中的「工具栏设置…」入口
  - 去掉主窗口底部状态栏（`buildStatusBar` 移除）
  - 统一栏高：菜单栏、标签栏、地址栏（含内嵌过滤控件）统一 30px，栏内输入框/下拉框/图标按钮 26px（`ui/UiMetrics.h`，主题 QSS 同步调整 `QMenuBar::item`、`QTabBar::tab`）
  - 过滤栏并入地址栏右侧：快速过滤框固定 150px、类型选择框限宽 96px，去掉单独一行过滤栏
  - 地址栏前进/后退/上一级/刷新改用主题图标（`go-previous`/`go-next`/`go-up`/`view-refresh`，缺失时回退标准图标），解决颜色过淡
  - 修复状态栏持续「正在加载」与页面闪烁：inotify/操作完成后改为静默刷新（内容未变化不通知视图、不重建列表），`FileListModel` 行结构一致时原地更新数据（不重置滚动/选中），选中集合未变化时跳过重选；`DirectoryLoader` 增加最大 2000 次的空目录探测（`FileEntry::isEmptyDir`）
  - 修复双击文件不打开：默认打开失败时回退 `xdg-open` / `gio open`；刷新抖动修复后双击不再被列表重建打断
  - 双击列表空白区域返回上一级目录（`FileView::blankDoubleClicked`）
  - 文件列表：最近 3 天内修改过的文件夹文件名显示绿色；空文件夹显示紫色文件夹图标（`IconProvider::emptyFolderIcon`）
  - 侧栏设备分组简化：只显示「数据盘」「文件系统」「光驱」，过滤 snap/run/boot 与虚拟文件系统挂载；已配置的 FTP/SFTP/WebDAV 远程连接显示在「网络」分组，点击直接在面板打开
  - 快速检索页搜索框与筛选/设置合并为单行（类型、位置、大小、时间下拉与内容开关去标签改用提示）
  - 「关于秒览」显示版本号与「出品人：日新月异」

## 1.8.2 — 2026-12-16

- 延续长尾效率功能：任务队列面板
  - 新增 `domain::OperationTaskInfo` 与 `OperationEngine::tasks()` / `queueChanged()` 信号：返回「运行中（含暂停状态）+ 按 FIFO 排队的等待中」任务快照，描述区分运行中「正在…」与排队中动词短语
  - `FileActions` 门面新增 `taskQueue()` 与 `queueChanged` 信号转发
  - 新增非模态 `TaskQueueDialog`（`ui/dialogs/TaskQueueDialog.h/.cpp`）：实时列出任务与状态（进行中/进行中 N%/已暂停/等待中），支持选中运行中任务暂停或继续、取消所选（含排队任务）、全部取消（二次确认）；随任务开始/结束/暂停/队列变化自动刷新
  - 命令 `app.task_queue`「任务队列…」接入工具菜单（可自定义快捷键/工具栏）
  - 测试：`test_operations` 新增 `taskQueueSnapshot`（运行中 + 排队快照与描述、暂停/继续状态、取消排队任务、放行后队列推进并清空、门面信号转发）

## 1.8.1 — 2026-12-16

- 修复 1.8.0 CI 单测失败（`TestSearch::contentIndexingAndSearch`）：`IndexStore::deleteEntryByPath` / `deleteEntryTree` 在删除条目之后才清理内容行，导致按路径子查询已为空、`content` 残留；改为先清理内容行再删除条目

## 1.8.0 — 2026-12-16

- 修复 1.7.9 CI 编译失败：`SearchServiceLifecycle.cpp` 缺少 `InotifyTreeWatcher` 头文件（补 `#include "platform/linux/InotifyTreeWatcher.h"`）；1.7.8 因新提交取消未完成验证，与 1.7.9 一并在此版本通过

## 1.7.9 — 2026-12-16

- 延续计划第 5 项：快捷键方案预设（内置方案 + 自定义方案 + 导入导出）
  - 新增 `commands::ShortcutPresets`：内置方案「秒览默认」「传统双栏（F 键）」（F5 复制、F6 剪切、F7 新建文件夹、F8 删除到回收站、Ctrl+R 刷新）、「精简键位」（关闭标签与视图切换类快捷键）
  - `ShortcutController` 新增方案接口：`presets`（内置 + 用户另存）、`activePresetId`、`applyPreset`（清空旧覆盖后整体套用，先校验可解析性与键位冲突，写盘失败回滚）、`savePreset`（当前覆盖另存命名方案，禁止重名/空名）、`removePreset`（内置方案不可删除；删除当前方案回到自定义）、`exportShortcuts` / `importShortcuts`（JSON 文件，格式 `miaolan-shortcuts` v1，导入前做冲突校验，QSaveFile 原子写盘）
  - 配置键：`shortcutScheme`（当前方案 ID，手动修改快捷键或重置时清空/回到 `default`）、`shortcutSchemes`（用户另存方案数组）
  - 快捷键设置对话框：新增「快捷键方案」下拉框（含「（自定义）」占位与作用说明）及「应用方案」「另存为…」「删除方案」按钮；底部新增「导出…」「导入…」按钮；方案变化自动刷新表格与方案状态（新增 `ShortcutSettingsDialogSchemes.cpp`）
  - 测试：`test_customize` 新增 `shortcutPresetSchemes`（内置方案逐个应用校验、切换与手动修改状态、另存/重名/空名、删除内置与未知方案、重载持久化、默认/精简方案、导入导出往返、冲突与非法文件拒绝、只读配置回滚）

## 1.7.8 — 2026-12-16

- 修复 1.7.7 CI 链接失败：恢复 `SearchService::~SearchService` 定义（拆分到 `SearchServiceLifecycle.cpp`），先置停止标志、停止目录监听并等待后台线程池清空后再析构

## 1.7.7 — 2026-12-16

- 延续计划第 4 项：麒麟真机验收与打包
  - deb 打包新增 AppStream 元数据 `miaolan.appdata.xml`（安装到 `/usr/share/metainfo`，应用商店/软件中心可识别）
  - 新增维护脚本 `packaging/kylin/postinst`、`postrm`（存在 `update-desktop-database` / `gtk-update-icon-cache` 时刷新桌面数据库与 hicolor 图标缓存，失败不阻断 dpkg），经 `CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA` 打入 deb
  - CI「校验 deb 字段与内容」：除字段外检查 deb 内包含可执行文件、desktop、图标、appdata 以及 postinst/postrm 控制脚本
  - 新增 `docs/麒麟安装与验收.md`：产物与依赖、安装/升级/卸载、真机验收清单（安装集成 / 浏览 / 文件操作 / 快速检索 / 远程传输 / 系统集成）、已知限制与验收记录模板；README 同步当前状态与文档列表

## 1.7.6 — 2026-12-16

- 修复 1.7.5 CI 编译失败：`QuickSearchPanelSearch.cpp` 缺少 `<QCheckBox>` 头文件

## 1.7.5 — 2026-12-16

- 延续计划第 3 项：全文内容检索（文本文件内容索引）
  - 索引库 schema 升级到 v2：新增 `content(entry_id, source_id, mtime, text)` 表；条目删除/移除数据源时同步清理内容行（`IndexStore::deleteContentForPathsLocked`）
  - `IndexStore` 新增内容接口：`loadContentCandidates`（仅本地非远程、非目录、≤1 MB、无内容或 mtime 变化的条目）、`upsertContent`、`searchContent`（多词 AND、ASCII 大小写不敏感、`%`/`_` 按字面转义、limit 截断）、`contentRowCount`、`clearContent`
  - 新增 `services::ContentIndexer`：文本文件白名单（常见文本/代码/配置/日志扩展名与 Makefile/README 等特殊名），拒绝二进制（前 8 KB 含 NUL），解码优先 BOM → UTF-8 → GB18030；非文本/空/二进制写入空内容占位避免重复读取；支持取消与单次上限
  - `SearchService` 新增 `setContentIndexing` / `isContentIndexing`：扫描结束时补齐内容索引，inotify 变更经 1.5 秒防抖后增量补齐（新增 `SearchServiceContent.cpp`）
  - 检索合并：`FilterSpec::searchContent` 开启时，`SearchEngine::search` 在文件名命中之外合并内容命中（`MemoryIndex::resultsForPaths` 应用相同的类型/扩展名/大小/时间/路径筛选并按路径去重，文件名命中优先，总数受 limit 限制）
  - 设置与界面：`QuickSearchController` 新增 `search/contentEnabled` 持久化开关（默认关闭）；索引设置新增「索引文本文件内容」复选框；检索页筛选栏新增「搜内容」开关（「清除筛选」时复位）
  - 修复 1.7.4 CI 编译失败：`IndexSettingsDialog.cpp` 缺少 `<QSpinBox>` 头文件
  - 测试：`test_search` 新增 `contentIndexingAndSearch`（类型识别、二进制/GB18030/BOM 解码、内容索引与增量重建、字面通配符、多词与关系、引擎合并去重与筛选、条目删除清理）；`test_remoteindex` 新增内容索引开关持久化校验

## 1.7.4 — 2026-12-16

- 延续计划第 2 项：远程索引自动化与 WebDAV 支持
  - 远程索引定时自动刷新：`QuickSearchController` 新增 `search/remoteAutoRefreshMinutes`（默认 30 分钟，0 关闭，范围 0–1440），启动与保存配置后启动定时器，到点后台同步全部远程索引源；新增 `setRemoteAutoRefreshMinutes` / `remoteAutoRefreshMinutes` / `isRemoteAutoRefreshActive`
  - 索引设置对话框「远程索引源」新增「自动刷新间隔」数值框（0 显示为「关闭」），保存时校验并持久化
  - 新增 WebDAV 远程协议（`RemoteProtocol::WebDav` / `WebDavs`，协议键 `webdav` / `webdavs`，默认端口 80 / 443）：支持 `webdav://`、`webdavs://`、`http://`、`https://` 主机前缀自动识别；`makeRemoteUrl` 生成 `http(s)` 地址
  - 新增 `services::RemoteDav`：`PROPFIND Depth:1` 列表并解析 207 Multi-Status（collection / getcontentlength / getlastmodified、百分号编码与绝对 URL 的 href、忽略非 200 propstat、跳过请求目录自身）；`MKCOL` 新建目录、`MOVE`（Destination + Overwrite）重命名、`DELETE` 删除；上传/下载复用 PUT/GET 并开启 HTTP 错误即失败、关闭上传续传
  - 远程连接对话框新增「WebDAV（HTTP）」「WebDAV（HTTPS）」协议选项；远程索引源分组标题与提示同步补充 WebDAV 与自动刷新说明
  - 测试：`test_remote` 新增 WebDAV 协议键/标题/端口/URL/主机前缀识别与 Multi-Status 解析用例；`test_remoteindex` 新增自动刷新间隔校验、持久化与定时器启停用例

## 1.7.3 — 2026-12-16

- 修正 `test_remote.cpp` 递归传输测试：下载桩在成功用例中误对 `b.txt` 返回失败，改为可通过开关控制失败项

## 1.7.2 — 2026-12-16

- 延续计划第 1 项：远程传输增强
  - 整目录递归上传/下载：新增 `services::RemoteTransfer`（`download` / `upload` / `lookup`），按父目录列表识别远程路径类型，目录递归建目录并逐文件传输；目录层级上限 32；单个子项失败累计计数不中断其余传输；可注入远程操作实现用于离线测试
  - 断点续传：`RemoteClient::download` 改用 `.part` 临时文件并支持 `CURLOPT_RESUME_FROM_LARGE` 从已完成偏移续传，成功后再原子落盘；失败保留 `.part` 供下次继续，续传失败自动清除临时文件从头重试一次；`RemoteClient::upload` 按远程已有文件大小设置续传偏移，失败回退完整重传
  - 传输进度：`RemoteClient::download/upload` 增加进度回调（`CURLOPT_XFERINFOFUNCTION`）；`RemoteController` 新增 `transferProgress` 信号（约 120ms 节流），远程面板状态行实时显示「传输中：项目 百分比」
  - 远程↔远程复制：`RemoteController::copyRemoteEntries` 经本地临时目录中转（先下载后上传），支持多选与目录；远程面板右键新增「复制到对面远程面板」，双栏拖拽支持远程→远程复制与目录拖放
  - 上传/下载放开目录：移除「文件夹暂不支持上传/下载/远程间直传」限制；远程右键新增「上传文件夹到此目录…」；剪贴板粘贴与「上传所选到远程面板」支持文件夹；拖拽本地混合多连接远程项按连接分组下载
  - 拆分 `RemoteClientTransfer.cpp` / `RemoteControllerCopy.cpp` / `PaneWidgetRemoteUpload.cpp`，抽出 `RemoteClientSupport.h` 共享 libcurl 辅助
  - 扩展 `tests/unit/test_remote`：内存远程树验证递归下载/上传、进度标签、失败计数、目录创建失败、断点续传与复制参数校验

## 1.7.1 — 2026-12-16

- 修正 `test_remoteindex.cpp` 子目录读取失败用例：传入默认排除规则，使期望条目与非排除场景一致

## 1.7.0 — 2026-12-16

- 修复 `RemoteIndexer::apply` 调用了不存在的 `IndexStore::deleteEntryPath`，改为 `deleteEntryByPath`

## 1.6.9 — 2026-12-16

- 修复 `QuickSearchControllerRemote.cpp` 未限定 `services::RemoteIndexer` 命名空间导致的编译错误
- `test_remoteindex.cpp` 改用显式构造 `QVector` 传入远程索引源列表，避免依赖初始化列表隐式转换

## 1.6.8 — 2026-12-16

- M6 批次 8：远程索引源纳入快速检索（FTP / FTPS / SFTP）
  - 新增 `services::RemoteIndexer`：递归列出远程目录并生成 `remote://<连接 ID><远程路径>` 伪路径条目（`SourceType::Ftp`）；复用隐藏项与排除规则；子目录读取失败不中断并计数，根目录不可读/路径非法/超过 20 万条时整体报错不写索引；支持取消；`apply` 将结果增量写入索引库（相同项不重复写、远程侧已删除项清理、更新数据源同步时间与状态）
  - `IndexStore` 新增 `updateSource`（更新数据源根目录、启用状态、最后同步时间与状态）
  - `SearchService` 新增远程索引源同步（独立远程线程池，不阻塞本地扫描与 inotify）：`syncRemoteSource` / `removeRemoteSource`，同源重复同步自动取消旧任务，结果经 `remoteSyncFinished` 回主线程并刷新内存索引；析构时取消并等待在途远程任务
  - `FilterSpec` 来源筛选生效：`matchesFilterValues` 新增来源类型参数（默认本地），可只检索本地或只检索远程
  - `QuickSearchController` 新增 `search/remoteSources` 配置读写：`saveRemoteSources` 校验连接存在、目录不重复且互不包含，移除的远程源清理索引，保存后自动同步；删除远程连接时自动清理对应索引源；启动时同步已配置的远程源；远程结果不请求本地预览
  - 索引设置对话框新增「远程索引源」：添加远程（选择连接 + 输入远程目录）、移除所选、立即同步；检索页新增「位置」筛选（全部位置 / 仅本地 / 仅远程）
  - 检索页打开远程结果时回到浏览页并在当前面板定位到对应远程目录/文件
  - 新增 `tests/unit/test_remoteindex`（第 24 套）：远程递归扫描（隐藏项/排除规则、子目录根）、根目录与子目录失败区分、取消与非法输入、索引写入/增量更新/过期清理与远程搜索、来源筛选、远程索引源配置校验与连接删除联动清理

## 1.6.7 — 2026-12-16

- 修复 `test_remotepane.cpp` 缺少 `using namespace miaolan::services;` 导致 `DirectoryLoader` 未声明的编译错误

## 1.6.6 — 2026-12-16

- M6 批次 7：远程面板集成（远程目录作为双栏标签页，与本地面板对照、拖拽传输）
  - 远程伪路径 `remote://<连接 ID><远程路径>`：新增 `makeRemoteTabPath` / `isRemoteTabPath` / `parseRemoteTabPath`；`PathUtils` 的 `clean` / `child` / `displayName` 与 `NavigationHistory::parentPath` 识别远程路径，标签标题显示「连接名 · 目录名」
  - `PaneController` 新增远程标签支持：`isRemoteTab` / `remoteConnectionId` / `remoteCurrentPath` / `openRemote` / `openRemoteInNewTab`；`reload` 对远程路径改走 `RemoteController::listRemote`（不经本地加载器与 inotify），`listFinished` 回填为文件条目并复用排序/筛选/选择管线；`goUp`、地址栏输入相对路径均按远程目录解析；本地加载与远程加载结果按请求号隔离
  - `WorkspaceController` 接收并暴露 `RemoteController`，`Application` 提前创建远程控制器并注入
  - 地址栏：远程路径显示「远程 › 目录 › …」面包屑（可点击跳转），隐藏收藏星标；远程标签禁用目录树与本地预览
  - 面板远程操作：右键菜单（打开/下载到本地、下载所选、上传文件到此目录、新建文件夹、重命名、删除、全选、刷新）；本地右键菜单在对面为远程面板时增加「上传所选到远程面板」；右键/工具栏命令在远程面板自动分流（打开/下载、新建文件夹、重命名、删除、粘贴上传）
  - 双栏拖拽传输：本地 → 远程上传，远程 → 本地下载（跳过目录，提示不支持整目录下载与远程间直传）；`FileListModel` 不再把远程路径写入外部 URL 列表
  - 本地专属命令在远程面板给出提示而非误操作：属性、打开方式、查看/转换图片、发送到、双栏同步、递归查找、重复文件、同步/远端本地文件剪贴板等；压缩包内只读限制保持
  - 新增「工具 → 在面板中打开远程…」：选择已配置连接后把当前面板切到该远程目录
  - 新增 `tests/unit/test_remotepane`（第 23 套）：远程伪路径生成/解析/非法拦截、导航历史上溯、路径工具保持远程路径、面板进入远程标签与失败回显、上级/返回/相对路径解析、切回本地清除远程状态、新标签打开远程

## 1.6.5 — 2026-12-16

- M6 批次 6：图片格式转换
  - 新增 `domain::ImageConversion`：目标格式（PNG / JPEG / BMP）键名、扩展名与标题；转换选项校验与规范化（质量 1–100、最长边 0 或 16–16384 像素、输出目录须为绝对路径且去尾部斜杠、拒绝控制字符）；可转换图片扩展名判断与输出文件名生成（保留主文件名替换扩展名）
  - 新增 `services::ImageConverter`：批量读取源图（按 EXIF 方向自动摆正），按最长边等比平滑缩放（仅缩小不放大），`QSaveFile` 原子写入目标文件；目标已存在且未勾选覆盖时跳过并计失败；非图片/损坏图片/写盘失败逐项计入失败并记录首个错误，不中断整批；目标格式不支持写入时整体拒绝
  - 新增 `commands::FileActions::convertImages`：命令层入口，压缩包内项目（`archive:` 伪路径）只读拒绝
  - 新增「图片格式转换…」对话框（命令 `file.convert_images`）：列出输出文件名预览、目标格式、JPEG 质量、是否限制最长边及像素、可选输出文件夹、覆盖同名文件开关；完成后汇总成功/失败数量并刷新面板；接入文件菜单、右键菜单
  - 新增 `tests/unit/test_imageconvert`（第 22 套）：选项规范化边界、格式辅助函数、输出文件名规则、PNG→JPEG/BMP 转换与缩放尺寸校验、同名冲突跳过与覆盖、非图片与损坏文件失败计数、原地重新编码、参数校验与压缩包伪路径拒绝

## 1.6.4 — 2026-12-16

- M6 批次 5：属性批量编辑
  - 新增 `domain::AttributeChanges`：批量修改请求（权限位 0000–7777、所有者、属组、修改时间），校验至少一项修改、名称去空白限长并拒绝控制字符/`/`/`:`/空格、时间范围 1970–9999
  - 新增 `services::AttributeEditor`：逐项执行 `chmod` / `chown` / `utimensat`（保留原访问时间、不跟随符号链接），先统一解析用户名/组名（支持数字 UID/GID），名称无效时整体拒绝；符号链接跳过并计入失败，返回成功/失败计数与首个错误
  - `FileActions::applyAttributes` 作为命令层入口，压缩包内项目只读拒绝
  - `PropertiesDialog` 增加编辑区：勾选要修改的项后设置权限位（rwx×3）、所有者、属组、修改时间并「应用」；完成后提示成功/部分失败并刷新面板；多选时一次应用到所有选中项目
  - 新增 `tests/unit/test_attributes`（第 21 套）：请求规范化边界、权限/时间/同主修改、未知所有者整体拒绝、缺失路径与符号链接失败计数、压缩包伪路径拒绝

## 1.6.3 — 2026-12-16

- 修复 `RemoteDialog` 新增的远程「删除」按钮与连接管理「删除」按钮成员重名（`m_deleteButton`）导致的重定义编译错误，远程删除按钮改用 `m_deleteEntryButton`

## 1.6.2 — 2026-12-16

- M6 批次 4：远程目录基本操作（新建文件夹、重命名、删除）
  - `services::RemoteClient` 新增 `makeDirectory` / `renameEntry` / `removeEntry`：经 libcurl QUOTE 命令执行（FTP/FTPS 用 MKD、RNFR+RNTO、DELE、RMD；SFTP 用 mkdir、rename、rm、rmdir），禁止操作远程根目录，路径先规范化并校验
  - `commands::RemoteController` 新增 `makeRemoteDirectory` / `renameRemoteEntry` / `deleteRemoteEntries`：参数校验失败经 `transferFinished` 异步返回中文错误，实际执行在后台线程，结果汇总成功/失败数量；删除时文件夹只允许空文件夹
  - `RemoteDialog` 新增「新建文件夹」「重命名」「删除」按钮（重命名限单选、删除支持多选并二次确认），操作完成后刷新当前目录
  - 新增 `tests/unit/test_remote` 用例 `actionsValidateAndFailFast`：客户端参数校验快速失败、控制器参数校验与错误信号
  - 代码整理：`RemoteDialogForm.cpp` 承接连接管理槽函数，控制单文件行数

## 1.6.1 — 2026-12-16

- 修复 `test_remote` 两处断言：超长路径用例改由长段触发（纯 `/` 会先折叠为根路径）；凭据存储按用户名大小写敏感匹配（`Host@User`）

## 1.6.0 — 2026-12-16

- 修复 `RemoteDialogForm.cpp` 缺少 `<QPushButton>` 与 `<QLabel>` 头文件导致编译失败

## 1.5.9 — 2026-12-16

- M6 批次 3：SFTP / FTP 远程连接（连接配置、加密凭据、远程浏览与上传下载）
  - 新增 `domain::RemoteModels` / `RemotePaths`：协议（FTP / FTPS 显式 TLS / SFTP）、连接配置规范化校验（名称、主机含协议前缀/IPv6/端口、用户名、绝对路径、列表编码 UTF-8/GB18030）与 JSON 转换；远程路径规范化与安全文件名校验、URL 生成（默认端口省略、路径百分号编码）
  - 新增 `services::CredentialStore`：密码保险箱（32 字节随机密钥 + AES-256-CBC 加密 `credentials.dat`，文件权限 0600，配置与日志不落明文）
  - 新增 `services::RemoteClient` / `RemoteListing`：基于 libcurl 的目录列表（FTP/FTPS 优先 MLSD、失败回退 LIST，SFTP 目录列表）、文件下载（QSaveFile 原子写入）与上传；解析 MLSD / Unix ls -l / DOS 风格列表并支持 GB18030 文件名
  - 新增 `commands::RemoteController`：连接配置存 `remote/connections`（最多 50 条，同名/校验失败返回中文错误，写入失败回滚）；增删改时同步维护加密密码（支持保留、替换、清除）；列表/下载/上传在后台线程执行，结果经信号回到主线程，附带忙碌状态
  - 新增「工具 → 远程连接…」`RemoteDialog`：左侧管理连接（新建/保存/删除、协议/主机/端口/用户名/密码/记住密码/编码/初始路径），右侧浏览远程目录（前往、上级、刷新、双击进入）、多选下载到本地当前目录、上传本地文件到当前远程目录
  - 构建/打包：引入 `libcurl` 与 `OpenSSL::Crypto` 依赖；CI focal 容器安装 `libcurl4-openssl-dev libssl-dev`；deb 依赖追加 `libcurl4, libssl1.1`
  - 新增 `tests/unit/test_remote`（第 20 套）：协议与路径/URL 规则、连接校验与 JSON 容错、凭据加密存取与损坏回退、控制器增删改与持久化、写盘失败回滚、三种目录列表解析（含 GB18030）、请求快速失败

## 1.5.8 — 2026-12-16

- 修复 `QuickSearchPanel.cpp` 未包含 `commands/SearchPresetController.h` 导致 `m_presets->recordHistory` 编译失败

## 1.5.7 — 2026-12-16

- M6 批次 2：搜索索引增强（已保存搜索 / 搜索历史 / 按当前文件夹范围检索）
  - 新增 `domain::SearchPreset`：搜索条件（名称 + 关键词 + 类型分类 + 大小代码 + 时间代码 + 限定目录前缀）规范化校验与 JSON 转换，限制长度与字符集、校验大小/时间筛选代码合法
  - 新增 `commands::SearchPresetController`：读写 settings 的 `search/saved`（最多 50 个）与 `search/history`（最近 20 条，去重前插）；同名/超限/校验失败返回中文错误，写入失败回滚内存与设置根对象，载入时忽略损坏项
  - 检索页新增「保存搜索」「已保存」「历史」按钮：保存当前关键词与筛选条件、菜单载入或删除已保存搜索、点击或回车记录历史并可清空；应用预设时同步关键词/类型/大小/时间与目录范围
  - 新增「查找 → 在当前文件夹中搜索」命令（`search.in_folder`）：进入检索页并限定范围到当前面板目录，筛选行显示范围标签并可一键清除；普通进入检索页时自动清除范围
  - `SearchFilter` 修正：范围前缀为根目录 `/` 时匹配所有绝对路径
  - 新增 `tests/unit/test_searchpreset`（第 19 套）：预设规范化与边界、JSON 往返与容错、控制器增删改与持久化、历史去重与上限、损坏配置忽略、写盘失败回滚、根前缀匹配

## 1.5.6 — 2026-12-16

- 修复 `SyncDialogActions.cpp` 缺少 `<QLineEdit>` 头文件导致编译失败

## 1.5.5 — 2026-12-16

- 修复 `DirectoryComparer` 读取修改时间误用 `SideItem::lastModified()`（应为 `QFileInfo::lastModified()`）导致编译失败

## 1.5.4 — 2026-12-16

- M6 批次 1：双栏目录比较与同步（差异视图 → 勾选动作 → 同步预览与计划保存）
  - 新增 `domain::SyncModels` / `SyncPlan`：差异类型（相同/仅左/仅右/不同）与动作（不处理/左→右/右→左）、默认建议动作（仅一侧复制、两侧取较新，类型冲突或时间相同不处理）、相对路径安全校验、计划 JSON（`miaolan-sync-plan` v1）
  - 新增 `services::DirectoryComparer`：按相对路径对齐左右目录，比较类型/大小/修改时间（默认 2 秒容差），可选递归与隐藏项；一侧独有目录不展开子项
  - 新增 `commands::SyncController`：左右目录校验（存在、为目录、不能相同或相互包含）、动作设置与合法性校验、按勾选生成复制任务（祖先已复制时跳过子项）、同步计划导出/导入（导入时重新比较并套用仍适用的动作）
  - `OperationEngine` 复制新增预设冲突策略参数，默认仍弹窗询问；同步复制预设为覆盖，避免逐个确认
  - 新增「工具 → 双栏同步…」`SyncDialog`：左右目录与比较选项、差异表格（状态/左右大小时间/动作）、多选设置动作、保存/导入计划、确认后执行
  - 新增 `tests/unit/test_sync`（第 18 套）：模型校验、比较器各分支与选项、计划 JSON 容错、控制器动作校验、执行（覆盖/目录/跳过未勾选）、计划导出导入与错误路径

## 1.5.3 — 2026-12-16

- 修复 `test_scripting.cpp` 缺少 `using namespace miaolan::services;` 导致 `DirectoryLoader` 未声明

## 1.5.2 — 2026-12-16

- M5 批次 8（收尾）：脚本扩展评估——可选编译开关 `MIAOLAN_ENABLE_SCRIPTING`（默认 `OFF`）
  - 新增 `commands::ScriptController` / `ScriptApi`：编译开启时用 `QJSEngine` 执行 JavaScript，仅暴露全局对象 `miaolan`（`execute(id)` 调用命令总线、`commands()`、`activePane()/pane(i)` 只读面板快照、`log()` 输出）；不提供文件/网络/进程接口；默认关闭构建保持同一接口并返回明确中文错误
  - 新增「工具 → 运行脚本…」`ScriptDialog`：编辑或载入 `.js`（上限 1 MB）、手动运行、输出日志与返回值；未启用构建给出提示并禁用编辑与运行
  - 构建/打包：`MIAOLAN_ENABLE_SCRIPTING=ON` 时查找 Qt5Qml 并私有链接 `Qt5::Qml`，deb 追加 `libqt5qml5` 依赖；默认 OFF 构建不引入 QtQml
  - CI：`verify-x64` 安装 `qtdeclarative5-dev` 并以 `-DMIAOLAN_ENABLE_SCRIPTING=ON` 编译测试（覆盖开启路径）；`kylin-arm64-deb` 保持默认 OFF（覆盖关闭路径与默认 deb）
  - 新增 `tests/unit/test_scripting`（第 17 套）：开启/关闭分支、命令执行、日志信号、语法与运行时错误、脚本文件读取与大小限制、面板快照
  - 新增 `docs/脚本扩展评估.md`：评估结论、启用方式、脚本 API、安全边界与后续建议；README/设计方案同步

## 1.5.1 — 2026-12-16

- 修复 `test_filetypes` 使用 `QTEST_MAIN` 在无显示服务器环境初始化 xcb 失败：改为 `QTEST_GUILESS_MAIN`

## 1.5.0 — 2026-12-16

- 修复 `MainWindowTools.cpp` 缺少 `<WorkspaceController>` 头文件导致的编译失败

## 1.4.9 — 2026-12-16

- 修复 `FileTypeSettingsDialogActions.cpp` 缺少 `<QComboBox>` 头文件导致的编译失败

## 1.4.8 — 2026-12-16

- M5 批次 7：自定义文件类型编辑器（数据驱动 JSON，保存在 `settings.json` 的 `fileTypes` 键，不改动系统 MIME 数据库）
- 新增 `domain::FileTypeRule`：扩展名 → 类别（文档/图片/视频/音频/压缩包/其他）、主题图标名、行颜色（#RGB/#RRGGBB）、自定义打开命令与参数模板；规范化与中文校验（扩展名不含点号且 ≤16 字符、图标名限安全字符、打开命令须为绝对路径或 PATH 命令名、未设命令时禁止参数模板、参数模板复用「发送到」占位符 `%f/%d/%n/%%`）；JSON 往返，字段类型或取值非法即判为无效规则
- `domain` 生效规则表：`setActiveFileTypeRules` / `activeFileTypeRuleForSuffix/Name`，`kindOf` 与 `typeDescription` 优先采用自定义规则（目录始终为文件夹）；`IconProvider` 支持自定义主题图标，`FileListModel` 支持自定义行前景色（元数据颜色优先）
- 新增 `commands::FileTypeController`：增删改、重命名扩展名（冲突拒绝）、清空全部规则，读写 `settings.json` 的 `fileTypes` 键，写盘失败时内存/配置/生效表整体回滚；`openCustom()` 按规则命令与参数模板启动外部程序（未配置命令时保持系统默认程序，命令不存在或启动失败给中文错误）
- 新增「工具 → 文件类型…」对话框：规则列表 + 扩展名/类别/图标/行颜色（带颜色选择）/打开命令（带浏览）/参数模板编辑，新增、保存、删除、清空全部规则；规则变化后自动刷新两侧面板
- 打开文件时优先按自定义规则命令启动（`MainWindow::openSelection`），压缩包内置浏览与文件夹导航逻辑不变
- 新增 `test_filetypes` 单测：字段规范化、规则校验与 JSON 容错、生效规则对分类/类型描述的影响、控制器增删改与跨重启持久化、损坏配置忽略、写盘失败回滚、自定义打开行为

## 1.4.7 — 2026-12-16

- M5 批次 6：全局热键唤起（X11）——新增 `domain::GlobalShortcut` 解析单个组合键为 X11 keysym 与修饰位（支持字母 A–Z、数字 0–9、F1–F24、Space/Tab/Backspace/Return/Enter/Escape/Insert/Delete/Home/End/PageUp/PageDown/方向键/Print/Pause；字母数字等须搭配 Ctrl/Alt/Super，仅 F1–F24 可无修饰；忽略小键盘等非全局修饰位），非法输入区分空序列、多组合键、不支持主键、缺修饰键并给出中文说明
- 新增 `platform::GlobalHotkey`：经 xcb 连接 X11 显示服务器，按锁定键（CapsLock/NumLock）共 4 种修饰组合抓取 root 窗口按键，任一被抓取即判定被其他程序占用并回滚；通过 `QSocketNotifier` 监听按键事件发出 `activated()`；析构/重注册时释放抓取
- 新增 `commands::GlobalHotkeyController`：读写 `settings.json` 的 `globalHotkey` 键（PortableText，空串 = 禁用）；设置/清除前校验并尝试注册，注册失败或写盘失败时恢复原热键与原配置；启动载入时注册失败仅保留配置文本不激活
- 「工具 → 全局热键…」对话框（录制组合键、应用、清除、当前生效状态提示）；按下全局热键时主窗口还原/显示并置前（`MainWindow::bringToFront`）
- 构建与打包：CMake 通过 pkg-config 引入 `xcb` 与 `xcb-keysyms`，CI 安装 `libxcb1-dev libxcb-keysyms1-dev`，deb 依赖增加 `libxcb1, libxcb-keysyms1`
- 新增 `test_globalhotkey` 单测（各主键与修饰符解析、错误分类与错误文案、控制器校验/拒绝不落盘、跨重启载入、非法与非字符串配置忽略；无 X11 显示环境验证注册失败不写配置）

## 1.4.6 — 2026-12-16

- 修复 `test_sendto` 两处用例预期：含 `%n` 但不含 `%f` 的模板按规则会在末尾追加选中路径（根目录用例改为 `%n=%f`）；成功添加前清空上次失败遗留的错误文本

## 1.4.5 — 2026-12-16

- M5 批次 5：「发送到」外部工具——新增 `domain::SendToTarget`（目标模型、名称/命令/参数校验、JSON 往返）与参数模板展开（`%f` 选中路径、`%d` 当前目录、`%n` 首个选中项名称、`%%` 百分号；未写 `%f` 时自动在末尾追加所有选中路径）
- 新增 `commands::SendToController`：目标增删改、同名拒绝、id 自动生成、读写 `settings.json` 的 `sendTo` 键（写入失败回滚内存与设置根对象，载入忽略非法与重复项），通过 `QProcess::startDetached` 启动外部程序并校验可执行文件（相对路径按工作目录解析）
- 「工具 → 发送到」子菜单：动态列出目标，把当前面板选中项（无选中时发送当前目录）交给目标程序；子菜单内「管理发送目标…」打开 `SendTargetsDialog`（目标列表 + 名称/命令/参数模板表单，支持新增、浏览选择程序、保存修改、删除，即时落盘）
- 新增 `test_sendto` 单测（字段校验与 JSON 往返、占位符展开各分支、控制器增删改/跨重启保留/损坏项忽略/写盘失败回滚、运行错误分支与正常启动）

## 1.4.4 — 2026-12-16

- 修复 `test_layout` 缺少 `using namespace miaolan::services;` 导致 `DirectoryLoader`/`SettingsStore` 未声明（编译失败）

## 1.4.3 — 2026-12-16

- M5 批次 4：命名布局另存/切换——`LayoutConfig` 增加 `previewVisible`；`PaneController::applyState` 整体应用标签布局（空面板/空路径回退主目录、活动标签夹紧、清空选择并重载目录）；`WorkspaceController::applyLayout` 应用面板标签、双栏/活动面板、分栏比例与预览可见性并发出 `layoutApplied`
- 新增 `commands::LayoutController`：命名布局名称规范化（去空白、≤64 字符、拒绝控制字符）、保存当前工作区/覆盖须显式确认、切换、删除、重命名与跨重启持久化（`settings.json` 的 `layouts` 键，写入失败回滚内存与设置根对象，载入时忽略损坏项）
- 「视图 → 布局」子菜单：列出已保存布局单击切换，「另存当前布局…」「管理布局…」注册为命令；新增 `LayoutManagerDialog` 管理布局（切换、用当前覆盖、重命名、删除，显示单/双栏与标签数摘要）
- 切换布局时主窗口同步分栏比例、面板可见性与活动面板状态；会话恢复同时保留预览面板可见性
- 新增 `test_layout` 单测（面板状态应用与异常输入、工作区布局应用与往返、布局控制器保存/覆盖/重命名/切换/跨重启保留/损坏项忽略、名称校验与写盘失败回滚）

## 1.4.0 — 2026-12-16

- 修正 `test_customize` 工具栏规范化用例预期：相邻分隔线折叠后中间保留一条分隔线（`nav.back | nav.up`）

## 1.3.9 — 2026-12-16

- 修复 `CommandRegistry::applyShortcutOverrides` 对未知键名的校验：Qt 将非法键名解析为 `Key_unknown` 而非空序列，现逐个按键拒绝；`test_customize` 同步修正工具栏追加命令顶替末尾分隔线的预期

## 1.3.8 — 2026-12-16

- M5 批次 3：`CommandRegistry` 支持默认快捷键、用户覆盖、冲突查询与覆盖表 JSON 序列化；新增 `commands::ShortcutController`（冲突校验、落盘、失败回滚，读写 settings.json 的 `shortcuts`）与 `commands::ToolbarController`（有序工具栏命令列表含分隔线，增删/移动/恢复默认/规范化，读写 `toolbar`）
- 「工具」菜单新增「快捷键设置…」「工具栏设置…」：快捷键对话框支持筛选、录制按键、冲突提示与恢复默认；工具栏对话框支持添加/移除/上移下移/分隔线/恢复默认并即时生效
- 菜单与工具栏动作按命令 ID 复用同一 `QAction`，快捷键统一取自命令注册表；启动时在命令全部注册后载入覆盖
- 新增 `test_customize` 单测（默认/覆盖/冲突/序列化、快捷键跨重启保留与写盘失败回滚、工具栏编辑/规范化/损坏配置回退/持久化与回滚）

## 1.3.5 — 2026-12-16

- 修复 `test_integration` 使用 Qt 5.12 不存在的 `QJsonValue::isDefined()`（改用 `!isUndefined()`）

## 1.3.4 — 2026-12-16

- 修复 `MainWindowTools.cpp` 缺少 `<QMenuBar>` 头文件导致编译失败

## 1.3.3 — 2026-12-16

- M5 批次 2：新增 `domain::MimeApps`（编辑 `mimeapps.list` 的 `[Default Applications]` `inode/directory`，保留其余段与键）与 `platform::DefaultFileManager`（`~/.config/mimeapps.list` 原子读写，注册/撤销默认文件管理器）
- 新增 `services::ConfigTransfer` 配置包（`format: miaolan-config`、版本校验、原子导出/导入）与 `commands::IntegrationController`；`SettingsStore` 增加 `rootObject()/replaceFrom()`；「工具」菜单提供「设为默认文件管理器」「导出配置…」「导入配置…」
- 新增 `test_integration` 单测（mimeapps 编辑与幂等/清除/异常输入、默认程序注册与保留用户配置、配置包校验与跨目录往返一致、控制器导出/导入与错误分支）

## 1.3.0 — 2026-12-16

- 修复 `test_theme` 用例名与 `domain::normalizeThemeColor` 同名导致成员函数遮蔽自由函数、编译失败（改用 `colorNormalization` 并限定调用）

## 1.2.9 — 2026-12-16

- M5 批次 1：新增 `domain::ThemeTokens` 语义色 token（亮/暗预设、颜色规范化、自定义叠层合并、JSON 序列化）与 `AppearanceController`（外观模式与自定义 token 的持久化，`appearance` 设置项）
- 新增 `ui::ThemeManager`：由 token 生成 QPalette 与全局 QSS 并应用到 QApplication；「跟随系统」且无自定义时恢复启动时系统原生配色；「视图 → 外观」菜单可切换跟随系统/亮色/暗色并立即生效
- `SettingsStore` 支持传入自定义配置目录（便于单测）；新增 `test_theme` 单测（颜色校验、预设合并、JSON 往返、模式键、外观设置跨重启保留与磁盘失败分支）

## 1.2.6 — 2026-12-16

- 修复 `matchesSearchCategory` 对未知类型分类的处理：此前非空未知分类会提前把目录排除，现与「全部类型」等价（目录与文件均不过滤）

## 1.2.5 — 2026-12-16

- 修复 `test_browse` 新增类型筛选用例中「未知分类等价全部类型」的排序预期（目录优先、名称升序为 `{0, 2, 1, 4}`）

## 1.2.4 — 2026-12-16

- 修复 `test_find` 递归查找用例的预期结果：追加自定义排除前 `skip/e.txt` 应命中（4 条而非 3 条）
- 新增浏览页「类型筛选」下拉入口（全部类型/文档/表格/演示/图片/音视频/压缩包/文件夹/其他），按标签页持久化到布局，与名称快速过滤叠加生效
- 新增检索页「列设置」菜单（名称/路径/大小/修改时间/类型列的显隐）；类型下拉抽出公共组件 `TypeFilterCombo`，检索页、递归查找、浏览页三处共用

## 1.2.1 — 2026-12-16

- 修复 `MetadataDialog.cpp` 缺少 `<QLabel>` 头文件导致编译失败；`test_metadata.cpp` 补 `<QByteArray>`

## 1.2.0 — 2026-12-16

- 修复 `DuplicateFinder.cpp` 缺少 `<QDateTime>` 头文件导致编译失败

## 1.1.9 — 2026-12-16

- 修复 1.1.1 的 CMake 源清单引用了未入库的 `FileListModelMeta.cpp`，导致 CI 生成的核心静态库缺少目标文件、全部测试链接失败
- 新增 `domain::FileMetadata` 与 `MetadataStore`：SQLite `metadata.db` 保存标签/星级/颜色/描述，含 schema 版本闸门、标签 JSON 序列化与全量读取
- 新增 `MetadataController` 命令层：内存缓存、标签去重/星级 0–5 夹取/预设颜色校验/清空即删除，并发出 `metadataChanged` 刷新列表
- 新增 `MetadataVisuals`：六种预设颜色映射为列表前景色、下拉色块图标与中文名，以及星级文本与工具提示拼装
- 文件列表呈现元数据：名称列追加星级、整行前景色着色、工具提示展示标签/星级/颜色/描述；元数据方法拆分到 `FileListModelMeta.cpp`
- 新增 `MetadataDialog` 标注对话框与文件面板右键「标注…」入口：支持多选批量应用与清除标注
- `Application` 装配 `dataBase/metadata.db` 并在启动时加载缓存注入工作区，标注重启后保留
- 新增 `test_metadata` 单测覆盖持久化/删除、schema 版本闸门、规范化与重启保留

## 1.1.1 — 2026-12-16

- 扩展 `SearchFilter` 公共工具：新增 `matchesFilterValues`（`MemoryIndex` 改为复用）与 `validateNamePattern`/`matchesNamePattern`
- 新增递归查找服务 `RecursiveFinder`：后台遍历目录树，支持子串/通配符/正则与大小写、类型/大小/时间筛选、默认排除规则、每 200 条批量回传、上限截断与取消
- 新增递归查找对话框 `RecursiveFindDialog` 及查找菜单「递归查找…」入口：双击打开、右键打开所在位置/复制路径，关闭自动取消任务
- 新增重复文件模型 `DuplicateModels` 与服务 `DuplicateFinder`：大小分组 → 前 4KB SHA-256 → 完整 SHA-256，支持最小大小、扫描上限、进度与取消
- 新增重复文件对话框 `DuplicateFilesDialog` 及查找菜单「重复文件…」入口：树形展示重复组与可释放空间，双击/右键定位到文件
- 新增命令层 `FindToolsController` 统一转发两类查找；`MainWindow` 接入查找菜单并复用打开/定位逻辑
- 新增 `test_find` 单测覆盖递归匹配/正则/排除/截断/取消、重复判定与控制器转发

## 1.0.4 — 2026-12-16

- 修复 `test_search.cpp` 新用例缺少 `using namespace miaolan::commands;`，`QuickSearchController`/`PaneController` 无法解析

## 1.0.3 — 2026-12-16

- 修复 `QuickSearchPanelSearch.cpp` 缺少 `<QTimer>` 头文件导致 `QTimer` 不完整类型编译失败

## 1.0.2 — 2026-12-16

- 修复 `QuickSearchController.cpp` 中 lambda 参数 `preview` 遮蔽构造函数参数触发 `-Wshadow`（重命名为 `data`）

## 1.0.1 — 2026-12-16

- 修复 1.0.0 仍残留的多余闭合花括号：`PaneControllerSelection.cpp` 在 `selectByPattern` 后误闭合 `namespace commands`，导致 `parentDirectory/revealPath` 定义失去类作用域

## 1.0.0 — 2026-12-16

- 修复 0.9.9 编译失败：`PaneControllerSelection.cpp` 命名空间结尾与 `parentDirectory` 定义之间被误拼接，恢复正确语法

## 0.9.9 — 2026-12-16

- M4 快速检索命令层 `QuickSearchController`：配置持久化（`search/roots`、`search/excludes`）、防串号查询转发、选中结果预览、索引维护入口与不可用根目录校验
- 快速检索页 `QuickSearchPanel`：搜索框 120ms 防抖（回车立即搜索）+ 类型/大小/时间筛选与清除 + 结果表 + 复用 `PreviewPanel` 预览 + 底栏（结果数/耗时/截断提示/索引状态），索引变更后自动刷新当前查询
- 结果表模型 `SearchResultModel`：名称/路径/大小/修改时间/类型五列、主题图标、表头排序与列显隐配置接口
- 结果动作：双击/回车打开、右键「打开所在位置 / 复制路径 / 复制名称」；`PaneController::revealPath` 打开父目录并在加载完成后选中目标
- 索引设置对话框 `IndexSettingsDialog`：根目录增删、排除规则编辑/恢复默认、校验根目录、重新扫描、重建索引
- 主窗口接入检索页并替换占位页；「查找」菜单新增索引设置与重新扫描；组合根接入 `SearchService`/`QuickSearchController`，`SearchService::configure` 合并配置只触发一次重扫
- 单元测试补充：控制器查询/配置保存/预览联动、`PaneController::revealPath` 跨目录与同目录定位

## 0.9.2 — 2026-12-16

- 修复 `test_search` 三处断言：前缀/子串分组内排序方向、重名项更新后仍保留同名文件（应为 2 条且新大小生效）、扫描 `changed` 仅统计写入（删除不计入）

## 0.9.1 — 2026-12-16

- 修复 0.9.0 编译失败：`InotifyTreeWatcher.cpp` 使用 `qWarning()` 缺少 `<QDebug>` 头文件

## 0.9.0 — 2026-12-16

- M4 快速检索内核（移植秒搜索引链路）：`IndexStore`（SQLite 索引库，sources/entries/changes 三表 + WAL，`PRAGMA user_version` 版本化并拒绝更高版本库）
- `MemoryIndex`（文件名二元组倒排索引：多关键词与关系、引号短语、前缀优先排序、扩展名/类型分类/仅文件夹/目录前缀/大小/时间筛选、按名+大小重复项分组）
- `LocalScanner`（后台全量扫描：隐藏项与默认/自定义排除规则、符号链接不跟进、按 size/mtime 增量写入、清理失效根与过期条目、可取消并汇报进度；目录级增量刷新会递归补全新出现的子目录）
- `SearchEngine`（从索引库重建/按变更日志增量同步内存索引，变更积压过多自动完整重建，并清理已同步日志）
- `SearchService`（单线程写池串行扫描/增量刷新，查询池并发异步查询并回主线程发 `searchFinished`，结果上限截断标记）
- `InotifyTreeWatcher`（递归 inotify 监听根目录与子目录：目录新建/移入自动挂监视、移出/删除清理监视、隐藏与排除目录跳过、队列溢出/根失效触发重扫）
- 单元测试 `test_search`（索引库持久化/子树删除/schema 拒绝、内存索引查询与筛选、扫描排除/增量/取消、服务增量同步含新建多级目录与目录改名、异步查询与截断）
- 构建依赖接入 SQLite3（CI 安装 `libsqlite3-dev`，deb 依赖增加 `libsqlite3-0`）

## 0.8.3 — 2026-12-16

- 修复 0.8.2 编译失败：拆分后的 `ArchiveReader.cpp` 补回 `<archive.h>`/`<archive_entry.h>`，`qstrcasecmp` 改用 `::strcasecmp`（`<strings.h>`）

## 0.8.2 — 2026-12-16

- 拆分 `ArchiveReader.cpp`（超 400 行上限）：公共支撑移入 `ArchiveReaderSupport.h/.cpp`（句柄/路径规范/打开与字符集配置），解压实现移入 `ArchiveReaderExtract.cpp`

## 0.8.1 — 2026-12-16

- 修复 GBK 压缩包中文文件名丢失：libarchive 文件名转换目标为当前 locale 字符集，C/POSIX locale 下中文转换失败；新增 `ArchiveReader::ensureUtf8Locale()`（进程内将 `LC_CTYPE` 提升为 C.UTF-8 等可用 UTF-8 locale，应用启动时调用），`hdrcharset` 依次尝试 CP936 / GBK / GB18030
- 修复 `ARCHIVE_WARN` 条目被丢弃：`ArchiveReader::list/readEntry/extractAll` 对带警告的头部照常处理条目（仅 FATAL/FAILED 中止）
- 修正 `test_archive` 伪路径清理用例：`x/../dir/sub/./` 规范化期望为 `dir/sub`（原用例输入写错）

## 0.7.8 — 2026-12-16

- 修复 0.7.7 编译失败（`-Werror=shadow`）：`PreviewPanel::setPreview` 与 `PaneWidget::onPreviewUpdated` 的参数 `data` 遮蔽 `QWidget::data`，参数改名为 `preview`

## 0.7.7 — 2026-12-16

- 修复 0.7.6 编译失败：`PaneController.cpp` 内 `ArchiveNavigator` 未限定 `services::` 命名空间（匿名命名空间 `normalizePath` 与 `reload` 共 6 处）

## 0.7.6 — 2026-12-16

M3 压缩包只读浏览与解压（8 项）：

- 修复 0.6.8 CI 编译失败：`ThumbnailCache::lookup` 命中时更新缓存文件修改时间改用 `QFile` 实例方法（`QFile` 无静态 `setFileTime`）
- 压缩包伪路径基础设施：`path::clean` / `path::displayName` 支持 `archive:<本地包>!/<包内路径>`，`NavigationHistory::parentPath` 支持伪路径上一级；新增 `ArchiveNavigator`（路径构造/解析、`pathForEntry`、`stripArchiveSuffix` 推导同名文件夹、包内目录折叠映射）
- 压缩包只读浏览：`DirectoryLoader` 对伪路径走 `ArchiveNavigator::listDirectory`（隐式目录合成 `isDir` 项）；`PaneController` 打开本地压缩包自动转根伪路径且伪路径不注册 inotify；双击本地压缩包进入内置浏览，包内子目录可继续进入
- 只读保护：伪路径 `openPath`/`openWith` 拒绝并提示先解压，`inspect` 返回只读提示；主窗口复制/剪切/粘贴/重命名/批量重命名/回收站/永久删除/新建/拖放落点在压缩包内统一拦截
- 解压引擎：`OpKind::ExtractArchive` + `OperationEngine::extractArchive` + `runExtract`（解压到此处 / 同名文件夹唯一化、进度上报、暂停/取消、拒绝路径穿越与失败清理）
- 解压命令与菜单：新增 `commands/FileActionsArchive`（`isArchiveFilePath` / `isArchivePseudoPath` / `isArchiveDirectory` / `archiveFolderName` / `archiveParentDir` / `extractArchive`），注册 `file.extract_here`「解压到此处」、`file.extract_to_folder`「解压到文件夹」并接入文件菜单与右键菜单，解压到此处前确认覆盖
- 压缩包内条目预览：新增 `preview::makeArchiveEntryPreview`，按需读取包内文本（1 MB 截断）/图片（`QImage::fromData` 路径改写为字节缓冲解码）并提示子目录/文档需解压；复用字节版文本/图片预览构建
- 新增 `test_archive` 单测：伪路径工具、GBK 名与隐式目录折叠、`DirectoryLoader` 伪路径加载、引擎解压与同名文件夹去重、非法子目录拒绝、取消与路径穿越、包内条目预览与只读拦截

## 0.6.8 — 2026-12-16

M3 效率工具（预览 / 缩略图 / 图片查看器，7 项）：

- 文本编码探测 `infra::TextCodec`：严格 UTF-8 校验、UTF-8/UTF-16 BOM、GB18030（兼容 GBK/GB2312）回退
- 接入 `libarchive`（CMake `find_package(LibArchive)`、CI 安装 `libarchive-dev`、deb Depends 增加 `libarchive13`），新增 `ArchiveReader`：列清单、读取条目、安全解压（拒绝路径穿越、跳过符号链接、保留权限与时间）
- GBK 压缩包文件名兼容：无 UTF-8 标志的 zip 条目按 CP936/GB18030 正确解码（测试内手工构造 GBK zip 样本验证）
- 预览服务 `PreviewService` + Provider：文本（二进制检测/1 MB 截断）、图片（`QImageReader` 缩放限幅）、PDF（`pdftotext`）、Office 文本（docx/xlsx/pptx/odt/ods/odp，旧版走 antiword/catdoc/catppt 可选探测）、压缩包清单（前 500 项）
- 可切换预览面板：`PreviewPanel`（图片/文本/清单/提示）+ 每面板 `PreviewController` 代次号丢弃过期结果 + `view.toggle_preview`（Ctrl+P）命令
- 图片查看器 `ImageViewerDialog`：上一张/下一张、放大/缩小、左右旋转、适应窗口及方向键/`+`/`-`/`R` 快捷键，`file.view_image` 命令接入菜单与右键菜单
- 缩略图磁盘缓存 `ThumbnailCache`：`dev/ino/mtime/size` 哈希 key、`QSaveFile` 原子写入、按最近修改时间淘汰；新增 `test_preview` 单测覆盖编码、GBK zip、路径穿越拒绝、缓存命中与淘汰、预览构建与防串台

## 0.6.1 — 2026-12-16

- 修正 `test_rename` 空名称用例：带扩展名的文件清空基名后得到 `.txt` 仍属合法，改用无扩展名样本验证空名称报错

## 0.6.0 — 2026-12-16

M3 批量重命名（5 项）：

- 重命名模板纯函数（`services/rename/RenameTemplate`）：`{name}` 基名、`{ext}` 扩展名、`{n}` / `{n:3}` 计数器、`{date}` 日期、`{{ }}` 转义
- 批量重命名计划（`services/rename/RenamePlan`）：正则替换基名 + 模板展开 + 计数器步长，名称合法性校验与冲突检测（目标已存在、最终名称重复）
- 批量重命名对话框：模板/正则/起始序号/步长实时预览表格，存在问题或无需改名时禁用确认
- 操作引擎 `BatchRename`：两阶段（临时名 → 最终名）重命名避免循环/链式互相覆盖，失败或取消自动回滚；撤销栈支持批量重命名反向还原
- 文件菜单与右键菜单「批量重命名…」命令 + `test_rename` 单测（模板展开、计划校验、引擎执行/循环互换/冲突中止/撤销）

## 0.5.5 — 2026-12-15

- 补齐 UI 层显式头文件：`FileViewInteraction.cpp` 增加 `<QStackedWidget>`，`PropertiesDialog.cpp` 增加 `<QStringList>`，不再依赖高版本头文件的间接包含

## 0.5.4 — 2026-12-15

- 修复 `OperationEngine::startNext` 工作线程 lambda 未捕获 `taskId` 导致的编译错误

## 0.5.3 — 2026-12-15

M2 文件操作（19 项）：

- 选择模型：`PaneController` 按文件名维护选择集合（刷新/过滤后保留仍存在的选中项），视图选中同步
- 全选（Ctrl+A）、反选（Ctrl+Shift+I）、按模式选择（子串 / `* ?` 通配符 / `/正则/`）、清空选择
- 右键菜单：打开、打开方式、剪切/复制/重命名、删除到回收站/永久删除、属性、粘贴、新建、选择、刷新
- 内部文件剪贴板（复制/剪切/粘贴），同步写入系统剪贴板 `text/uri-list` + `x-special/gnome-copied-files`
- 粘贴外部剪贴板文件（默认为复制，识别 GNOME 剪切标记），剪切粘贴成功后清空剪贴板
- 拖放：从文件视图拖出（URI + 内部面板标识）；拖入当前目录或目标文件夹条目
- 拖放修饰键与语义：同面板默认移动、跨面板/外部默认复制、Ctrl 强制复制、Shift 强制移动
- 文件复制引擎 `fileops`：`copy_file_range` 优先、失败回退 1 MB `read/write` 循环
- 复制原子性：同目录临时文件 `.miaolan-part-<pid>` → 原子 rename，保留权限与时间，符号链接不跟随
- 复制校验：禁止把目录复制进自身内部；目录合并覆盖；取消/失败自动清理临时文件与半成品目录
- 移动：同设备优先 `rename` 原子移动；`EXDEV` 跨设备（如 U 盘）复制后删除源
- 删除到回收站：freedesktop 规范（`~/.local/share/Trash/{files,info}`、`.trashinfo` 记录原路径与时间），支持跨设备
- 永久删除（Shift+Delete）：二次确认后递归删除，不可撤销
- 新建文件夹、新建文件、重命名（名称合法性校验、同名冲突处理、同目录重命名防覆盖）
- 后台操作引擎 `OperationEngine`：FIFO 队列、单工作线程、任务状态与进度信号
- 冲突处理：目标已存在时弹出对话框（覆盖 / 跳过 / 保留两者），支持「对后续冲突使用相同处理」
- 操作进度对话框：非模态、进度条、当前文件、暂停/继续、取消；取消后无 `.miaolan-part` 残留
- 会话内撤销栈（最近 50 条）：撤销复制/新建（移入回收站）、移动/重命名（移回）、回收站（从回收站还原）
- 属性对话框与打开方式：名称/位置/大小/时间/权限/所有者/链接目标；默认程序打开与 .desktop 应用列表打开

测试：新增 `test_operations` 覆盖复制文件/目录、冲突三分支、应用到全部冲突、取消清理临时文件、移动与撤销、重命名/新建与撤销、回收站与还原、选择集合工具。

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
