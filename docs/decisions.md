# 中文 DOS 游戏启动器 · 决策记录

> 按 `grill-me-zh` 流程记录：每轮盘问结束后追加。最新在最后。

## 2026-12-23 · 第一轮：目标与硬约束

### 已查明事实

- 游戏库：`games.json` 共 **1898** 款，全量约 **38.1 GB**。本机 C 盘剩 ~19 GB、D 盘剩 ~33 GB，不能全量装。
- 原始下载源 `https://dos-bin.zczc.cz/<游戏名>.zip` 当前返回 **502**。
- 实测可用替代源：
  - 元数据/简介/封面：`https://api.dos.lol/v1/games`（1897 款，缺「同级生2」；封面 `https://images.dos.lol/<image>`）。
  - 游戏包：`https://binary.dos.lol/<binary_jsdos>.zip`（HTTP 200，大小与 `games.json` 的 filesize 基本一致）。
  - zip 内部是 jsdos 包：游戏文件 + `.jsdos/dosbox.conf`（已带 `[autoexec]`：`mount c .`、`imgmount d ./cd.iso -t iso`、启动命令），可直接改写成 DOSBox-X 配置。
- 本机：Win10 19044；Qt **6.8.3** 已装（`D:\Dev\Qt\6.8.3\qt`，MinGW 13.1.0，CMake 4.5.1，Ninja）；**6.8.4** 仅为 7z 压缩包（未解压，7z 工具在 `D:\PortableApps\UniExtract\bin\x64\7z.exe`）；未安装 DOSBox。

### 已定决策

| # | 问题 | 决策 | 备注 |
|---|------|------|------|
| Q1 | 产品形态 | **A + 指定目录创建快捷方式**：独立启动器（图标/封面网格、搜索、分类），点图标即启动；另支持在指定目录生成快捷方式 | 快捷方式指向启动器 exe 并带游戏参数，复用同一套启动逻辑 |
| Q2 | 游戏来源 | **C**：本地 `games/` 目录优先；缺失时按需下载单游戏；下载地址可配置、可换镜像 | 全量 38GB 装不下，只装想玩的 |
| Q3 | DOSBox | **A**：随工具附带 **DOSBox-X** 便携版（自动下载到工具目录） | 中文/ISO/CUE/软盘镜像兼容性最好 |
| Q4 | 技术栈 | **Qt 6.8.4（C++）** | 具体用 6.8.4 解压还是 6.8.3、构建方式见第二轮 |
| Q5 | 列表范围 | 展示全部 1898 款；未安装置灰；点灰色图标提示可下载 | 元数据内置，封面按需拉取并缓存 |
| Q6 | 参数自动化 | 全自动生成 conf（按 executable/cdrom/floppy/img）+ 界面常用项可改（按游戏保存）+ 可编辑 conf 原文 | 常用项：全屏/比例/cycles/内存 |

### 被否决的备选

- Q1 B（只做桌面快捷方式）、C（两种都要但无指定目录）→ 改为「启动器 + 指定目录快捷方式」。
- Q2 A（全量预下载）、B（纯离线）→ 因 38GB 体积与下载源不稳定被否。
- Q3 B/C/D（Staging / 0.74-3 / 用户自装）→ 中文镜像兼容性优先。
- Q4 A（C# WinForms）、B（Python）、C（Electron）→ 用户改用 Qt 6.8.4。
- Q5 B（只显示已安装）、C（折叠）→ 用户要全部显示但置灰。
- Q6 B（不可改）→ 用户要 A+C 结合。

## 2026-12-23 · 第二轮：方案与交互

### 补充事实

- Qt **6.8.4** 已由用户配置（含 qmake / windeployqt / Qt6Widgets / Qt6Svg / Qt6Network），MinGW 13.1.0、CMake 4.5.1、Ninja 可用。注意当前 shell PATH 曾指向旧版 6.8.3，构建脚本需通过 `QT_DIR` / `CMAKE_PREFIX_PATH` 显式指定 Qt 套件目录。
- `binary.dos.lol` 的 zip 是 jsdos 重打包版，与 `games.json` 的 sha256 不一致，改用 zip 完整性校验（CRC）+ 可解压验证。
- `api.dos.lol/v1/games` 缺「同级生2」，该游戏元数据以 `games.json` 为准、包走本地导入。

### 已定决策

| # | 问题 | 决策 | 备注 |
|---|------|------|------|
| Q1 | Qt 6.8.4 | 使用 `D:\Dev\Qt\6.8.4\qt`；CMake + Ninja + MinGW 13.1.0 构建；windeployqt 打绿色目录 | 构建脚本显式指定 6.8.4，不依赖 PATH |
| Q2 | 下载源 | 默认 `dos.lol`：元数据/简介/封面走 `api.dos.lol` + `images.dos.lol`，包走 `binary.dos.lol`；保留 `dos-bin.zczc.cz` 备用；支持本地 zip 导入；zip 完整性校验 | 不做 sha256 校验（重打包不一致） |
| Q3 | 快捷方式 | 设置里指定输出目录（默认桌面）；一键为全部已安装生成/更新；单游戏可“创建快捷方式…”另选目录 | `.lnk` → 启动器 exe `--launch <identifier>`，图标由封面转 ico |
| Q4 | 数据目录 | 程序便携；游戏库目录可在设置中改，默认 `D:\DOSGames`，首次启动引导选择 | C 盘仅 19GB，默认放 D 盘 |
| Q5 | 灰色图标交互 | 详情弹窗：名称/类型/年份/大小/简介/按键说明 + 「下载并启动」「仅下载」；进度条可取消、可后台 | 简介来自 api.dos.lol |
| Q6 | 默认显示 | 窗口 1024×768 可拉伸、保持 4:3、自动锁鼠标、cycles=auto；Alt+Enter 切全屏；全局可改 + 单游戏覆盖 | — |
| Q7 | 第一版范围 | 网格+搜索+类型筛选+已安装/全部切换+详情弹窗+下载/取消+启动+卸载+打开目录+编辑 conf+快捷方式+设置页；不做手柄映射/云存档/成就/联机/自动更新 | — |

### 被否决的备选

- Q1 B（沿用 6.8.3）、C（双版本切换）→ 用户已配好 6.8.4。
- Q2 B（纯本地）、C（无备用源）→ 联网下载是核心体验，备用源防再挂。
- Q3 B/C（仅批量 / 仅单个）→ 两者都要。
- Q4 A（全放程序目录，C 盘空间不够）、C（分散到 AppData）→ 游戏库独立可配。
- Q5 B/C（卡片直下 / 简单确认框）→ 用详情弹窗承接简介与选择。
- Q6 B/C（默认全屏 / 原始分辨率）→ 窗口 1024×768 可切全屏。
- Q7 B（精简）→ 功能集保留。

## 2026-12-23 · 第三轮：体验细节

### 已定决策

| # | 问题 | 决策 | 备注 |
|---|------|------|------|
| Q1 | 元数据缓存 | **不内置快照**。程序设独立缓存目录 `cache/`（默认 `<程序目录>\cache`，设置可改）：首次启动提示下载游戏目录数据并显示进度；之后每次启动从缓存导入；封面按需下载进 `cache/covers/` | 缓存内容：`games.json`（仓库元数据）+ `meta.json`（api.dos.lol 的简介/封面 hash）+ 封面图 |
| Q2 | 界面风格 | 深色现代风：左侧类型/状态筛选 + 顶部搜索框 + 封面卡片网格 + 底部状态栏 | — |
| Q3 | 启动窗口行为 | 启动游戏时启动器隐藏，DOSBox-X 退出后恢复；桌面快捷方式启动时直接拉起 DOSBox-X，不显示主窗口 | — |
| Q4 | 存档处理 | 存档默认复制一份到 `<程序目录>\saves\<游戏名>\`；卸载时先备份存档再删游戏目录 | 用户明确指定路径，不弹询问框 |
| Q5 | 默认排序 | 仓库原顺序（经典优先），另支持按名称、年份、大小、类型排序 | — |
| 追加 | 检索 | 顶部搜索框：按中文名（简/繁）、英文名、标识符、类型匹配，支持拼音首字母（如 `xjqxz` → 仙剑奇侠传）；与类型/状态筛选可叠加 | 用户追加要求 |

### 被否决的备选

- Q1 A（内置离线快照）→ 用户改为「独立缓存目录 + 首次引导下载 + 每次从缓存导入」。
- Q2 B/C（浅色原生 / 仿网页）→ 深色现代风。
- Q3 B/C（后台保留 / 关闭）→ 隐藏并在退出后恢复。
- Q4 A（卸载时弹窗询问）→ 固定路径默认备份，不打扰。
- Q5 B/C（拼音排序 / 年份倒序）→ 仓库原顺序。

## 2026-12-23 · 收尾调整（共识确认后）

| # | 调整 | 说明 |
|---|------|------|
| 1 | 游戏目录默认 `<程序目录>\games\` | 不再默认 `D:/DOSGames`；设置可改 |
| 2 | 所有下载文件均校验 | 元数据 JSON 结构校验；封面实际解码校验；游戏 zip 全包 CRC + 解压逐条 CRC + 可执行文件存在性；DOSBox-X 大小 + SHA-256 + zip CRC + exe 存在；本地导入 zip 同样校验 |
| 3 | DOSBox-X 缺失则下载 | 程序目录下无 `dosbox\dosbox-x.exe` 时自动下载固定版本（2026.12.01 mingw64 portable）并校验解压；失败可手动指定路径 |
| 4 | 下载加速 | GitHub 资源走 `gh-proxy.org` 前缀（用户提供），失败自动回退直连 |
| 5 | 元数据缓存 | 首次启动引导下载 + 进度条，之后每次启动从 `cache/` 导入；设置里可「刷新元数据」 |

### 实现与验证记录

- 工具链：Qt 6.8.4 + MinGW 13.1.0 + CMake 4.5.1 + Ninja；`build.bat` 一键构建部署到 `dist/DosGameLauncher/`（34 MB 绿色目录），打包 `release/DosGameLauncher-win64-portable.zip`（14.2 MB）。
- `--selftest` 在干净发布目录全量通过（failures=0，约 65s，含元数据/DOSBox-X/游戏包下载校验、配置生成、DOSBox-X 实跑退出、快捷方式/图标、存档备份、损坏包拒绝）。
- 修复：封面同一 key 并发重复请求导致任务卡死（增加 in-flight 去重）。
- `--launch "吃豆人初代"` 实测：启动器隐藏拉起 DOSBox-X 并等待，游戏退出后启动器退出。

## 2026-12-23 · 修正（交付后）

| # | 修正 | 说明 |
|---|------|------|
| 1 | 程序目录内路径显示为相对路径 | `AppPaths::displayPath`：程序目录内显示 `cache` / `games` / `dosbox\dosbox-x.exe` 等相对路径；程序目录外显示完整路径（如桌面、`D://DOSGames`）；设置页输入支持相对路径（`resolveInputPath`）。状态栏、设置页、首次引导、卸载/快捷方式提示、配置编辑提示统一使用 |
| 2 | 暗色标题栏 | `Theme::applyDarkTitleBar` 调用 `DwmSetWindowAttribute(DWMWA_USE_IMMERSIVE_DARK_MODE=20，回退 19)`；`Theme::installDarkTitleBars` 安装全局事件过滤器，主窗口与所有对话框显示时自动生效；链接 `dwmapi` |
| 3 | 提供 qmake 工程 | 新增 `DosGameLauncher.pro` 与 `qmake_build.bat`，qmake + mingw32-make + windeployqt 实测构建成功（`dist_qmake`），与 CMake 工程等价 |
| 4 | 附带改进 | DOSBox-X 下载包在 `cache/tmp` 已存在且校验通过时直接复用（断点重试免重下） |

### 验证

- `--selftest` 全量通过（failures=0）：新增“程序目录内相对显示 / 程序目录外完整路径 / 相对输入解析 / 暗色标题栏 DWM 属性回读 dark=1”四项检查。
- 截图复核：设置页显示 `games`、`cache`、`dosbox\dosbox-x.exe`（桌面仍显示完整路径），主界面状态栏显示 `游戏目录：games`。
- 已重新打包 `release/DosGameLauncher-win64-portable.zip`。

## 2026-12-23 · 追加需求（zip 保留与目录导入）

| # | 需求 | 实现 |
|---|------|------|
| 1 | 增加选项，保留需要的游戏 zip（**默认开启**），保存目录 `cache\zips\`，文件名使用所下载游戏文件的名字 | `AppPaths::zipsDir()` = `<cache>/zips`；`AppSettings::keepGameZips()` 默认 `true`（`settings.ini` 的 `[download] keepZips`）；`DownloadManager::startGame` 安装成功后 `finishTempZip` 把临时 zip 移动（跨卷复制）到 `<cache>/zips/<下载文件名>`，关闭选项或校验/解压失败则删除；设置页「下载与导入」复选框控制 |
| 2 | 增加导入目录选项，将指定目录下所有 zip 结尾的游戏进行导入 | `DownloadManager::importZipDirectory(dir, onProgress)`：按文件名匹配 `binary_jsdos`（下载时的 hash 名）或 `<游戏名>.zip`，逐个 `installLocalZip`（CRC 校验 + 解压 + 可执行文件检查），重复/未匹配/失败分别统计；设置页「导入 zip 目录…」带进度与取消，结束后汇总报告 |

### 验证

- `--selftest` 全量通过（failures=0，约 81s）：新增「下载的游戏 zip 保留到 cache/zips」与「从 zip 目录批量导入（imported=1 failed=0 unmatched=0）」两项检查；`cache/tmp` 为空，`cache/zips` 保留吃豆人初代（12.9 KB）与 1942特种部队（19.6 MB）两个包。
- 设置页截图更新：新增「下载与导入」分组（默认勾选的保留复选框 + `zips 目录：cache\zips` + 「导入 zip 目录…」按钮）。

## 2026-12-23 · 发布包格式改为 7z

- 发布压缩包改用 **7z 格式**（7-Zip 26.02，`7z a -t7z -mx=9`）：`release\DosGameLauncher-win64-portable.7z`（9.72 MB，22 文件）与 `release\DosGameLauncher-src-1.0.0.7z`（1.25 MB，67 文件）；原 `.zip` 发布包已移除。
- `7z t` 校验两包均 `Everything is Ok`；解压后核对：便携包仅含 exe + Qt 运行库/插件（无运行时数据），源码包 67 个文件与工作区 md5 全一致。打包时须在对应根目录执行 7z（否则包内多出 `dist\` 前缀），且先删除旧包再新建（7z `a` 更新模式会保留旧数据使体积翻倍）。

## 2026-12-24 · 修复：中文路径的 zip 无法打开（导入时报校验错误）

- 现象：导入 `大航海时代2.zip` 报「压缩包校验失败：无法打开压缩包」；该文件 `7z t` 与 Python `testzip` 均正常（59 个 Deflate 条目，3,045,369 字节，标准 zip），且文件名正好匹配游戏标识 `大航海时代2`。
- 原因：`ZipUtil` 把路径经 `QFile::encodeName` 传给 miniz 的 `mz_zip_reader_init_file` / `mz_zip_validate_file_archive`，miniz 内部使用窄字符 `fopen`，在中文 Windows 上无法打开含非 ASCII 的路径（`MZ_ZIP_FILE_OPEN_FAILED`，代码 17）；纯 ASCII 路径（程序下载时的 `cache/tmp/<hash>.zip`）不受影响，所以之前自检未暴露。
- 修复（`src/ZipUtil.cpp`）：
  - 打开：`_wfopen(UTF-16 路径, L"rb")` → `mz_zip_reader_init_cfile` → `mz_zip_validate_archive`（不再使用按窄路径重开文件的 `mz_zip_validate_file_archive`）；CFILE 由调用方 `fclose`；
  - 解压：`mz_zip_reader_extract_to_callback` 流式写入 `QFile`（输出目录含中文也安全），CRC 仍由 miniz 校验；
  - 错误提示补全：代码 4「不支持的压缩方法（仅支持 Deflate / Store…）」、代码 5「压缩包已加密」、代码 7/8「不是有效的 zip 压缩包」。
- 验证：独立测试直接对用户文件 `release/大航海时代2.zip` 调 `ZipUtil::verifyArchive` 通过并 `extractAll` 出 59 个文件到中文输出目录，逐文件 CRC 与原包一致；`--selftest` 新增「中文路径/中文文件名 zip 校验通过」「从中文目录导入中文名 zip」两项，failures=0（约 66s）。

## 2026-12-24 · 追加需求（置顶功能与版权声明）

| # | 需求 | 实现 |
|---|------|------|
| 1 | 增加置顶功能，可在游戏排序时置于前列；如未设置置顶，优先排列已下载游戏，已下载游戏按原顺序 | `AppSettings` 新增 `pinnedGames()` / `isPinned()` / `setPinned()` / `setPinnedGames()`，持久化到 `settings.ini [pins] games`（列表空时 `st.remove("pins/games")` 避免 `@Invalid()`）；`MainWindow::rebuildList()` 分组优先级「置顶(0) → 已安装(1) → 其他(2)」，置顶组与已安装组按仓库原顺序（`a < b`），其他组按当前排序模式；右键菜单新增「置顶 / 取消置顶」，tooltip 追加「已置顶」；`GameCardDelegate::paint()` 在封面左上绘制蓝色「置顶」角标；`onStoreChanged()` 调用 `rebuildList()` 使安装状态变化即时影响分组 |
| 2 | 在窗口左下角位置增加版权声明，作者 `ferret@NJTech` | `MainWindow::buildUi()` 左侧栏底部 `QLabel#copyrightLabel`（类型列表下方空白区，居中自动换行），文本 `© 2026 ferret@NJTech 版权所有`；`Theme::styleSheet()` 新增 `QLabel#copyrightLabel` 样式（暗色 `#6b7485`，11px，顶部分隔线），与深色主题统一。2026-12-24 按用户红框示意由状态栏左下角调整至左侧栏底部 |

### 验证

- `--selftest` 新增「置顶记录写入/移除（`settings.ini [pins]`）」检查，failures=0（约 66s）；自检后 `data/settings.ini` 为空，确认无 `@Invalid()`。
- 主界面截图 `docs/screenshots/main.png` 复核：仙剑奇侠传带蓝色「置顶」角标排第一，1942特种部队、吃豆人初代（已安装，按原顺序）随后；左侧栏底部 `© 2026 ferret@NJTech 版权所有` 清晰可见，暗色风格与主界面统一，无重叠/裁切。

## 2026-12-24 · 主题系统（dark / light）· 第一轮盘问决策

用户请求：增加主题，原主题命名为 `dark`，新增 `light` 浅色主题（类似 Qt Creator Light 2024 风格），用户可切换亮色/暗色；带 `/grillme`。

| # | 决策 | 结论 |
|---|------|------|
| Q1 | 切换入口 | **A**：仅「设置」页新增「外观」分组下拉框（dark/light），不占用主界面顶部栏 |
| Q2 | 生效时机 | **A**：即时全局重绘（重新 `setStyleSheet` + 通知各窗口/卡片重绘 + 切换标题栏），无需重启、不必等保存 |
| Q3 | 默认与记忆 | **A**：默认 dark，切换后记住选择（`settings.ini`），下次启动沿用 |
| Q4 | light 配色 | **A**：贴近 Qt Creator Light 2024（浅灰白底、柔和浅灰面板/边框、深灰文字），强调色沿用现有蓝色 `#4c8dff` |
| Q5 | 持久化 | **A**：`settings.ini` 新增 `[ui] theme=dark\|light`，默认 dark 时留空不写，保持 ini 干净 |
| Q6 | 标题栏 | **A**：随主题切换 DWM 属性（dark→暗标题栏，light→亮标题栏），`applyDarkTitleBar` 扩展 bool 参数 |
| Q7 | 适配范围 | **A**：全量适配（QSS 控件 + `GameCardDelegate` 自绘卡片/置灰/角标/芯片/进度 + 标题栏），不改布局与功能；`--selftest` 覆盖两种主题 |

### 第二轮盘问决策
| # | 决策 | 结论 |
|---|------|------|
| Q2-1 | 设置页即时换肤与「保存/取消」语义 | **B**：切换下拉框仅即时预览换肤，点「保存」才把主题写入 `settings.ini`；点「取消」/关闭窗口回滚到打开设置前的主题（记录进入前主题，reject 时恢复并重绘） |

### 实现与验证（2026-12-24）
- `Theme.h/.cpp`：`Theme::Mode {Dark, Light}` + `name/fromName/currentMode/setCurrentMode` + `Theme::Notifier::changed` + `applyToApplication`；`palette(Mode)` 双调色板（light 为 Qt Creator Light 2024 风格，强调色沿用 `#4c8dff`）；`styleSheet(Mode)` 单模板 `@TOKEN@` 替换生成两套 QSS；`applyDarkTitleBar(widget, bool dark)` + `refreshTitleBars()` + 事件过滤器按当前主题设标题栏。
- `GameCardDelegate.cpp`：约 20 处硬编码暗色全部收敛到 `Theme::pal()`；`MainWindow` 连接 `Theme::Notifier::changed` 刷新网格视口。
- `AppSettings`：`theme()` / `setTheme()`（`[ui] theme`，默认 dark 时 `st.remove` 留空）；`main.cpp` 启动按已保存主题 `applyToApplication`。
- `SettingsDialog`：「外观」分组下拉框即时预览、`save()` 写盘、`reject()` 回滚 `m_initialThemeIndex`。
- `--selftest` 新增主题写入/恢复、两套 QSS 差异、dark 暗色标题栏与 light 亮色标题栏回读，failures=0（45.5s）。
- 视觉复核：`main.png`（dark）与新增 `main_light.png`（light）对比度清晰、无裁切；`settings.png` 展示「外观」分组（浅色）。

## 2026-12-24 · 设置页显示参数改双栏 · 第一轮盘问决策

用户请求：设置页面太高，将显示设置由纵列排布改为左右两栏、每栏纵列排布；带 `/grillme`。

| # | 决策 | 结论 |
|---|------|------|
| Q1 | 改动范围 | **A**：仅「设置」页的「默认显示参数」分组；「游戏设置」弹窗（`GameSettingsDialog`）不改 |
| Q2 | 字段分配 | **A**：按语义分 3+4 —— 左栏「显示」= 显示模式 / 窗口分辨率 / 画面比例；右栏「交互与性能」= 鼠标 / 音效 / CPU 速度 / 内存 |
| Q3 | 对话框宽度 | **A**：`setMinimumWidth` 640 → 约 760 以容纳两栏，高度由双栏自然降低 |
| Q4 | 其他分组 | **A**：「外观」「目录与组件」「下载与导入」保持原纵列不变 |

### 第二轮盘问决策
| # | 决策 | 结论 |
|---|------|------|
| Q2-1 | 两栏视觉组织 | **B**：仅两栏并排（各一个 `QFormLayout` 纵列），不加小标题与竖向分隔线，靠间距区分，保持简洁 |

### 实现与验证（2026-12-24）
- `SettingsDialog.cpp`：「默认显示参数」分组由单列 `QFormLayout` 改为 `QHBoxLayout` 包两个 `QFormLayout` 纵列（各 `setSpacing(10)`、标签右对齐，间距 28，无标题/分隔线）；左栏 显示模式/窗口分辨率/画面比例，右栏 鼠标/音效/CPU 速度/内存；`setMinimumWidth` 640 → 760。`GameSettingsDialog` 与其他分组未改。
- 验证：`build.bat` 成功；`--shot-settings` 生成 `docs/screenshots/settings.png`（light）复核双栏对齐、无截断/重叠、整体更紧凑；`--selftest` failures=0（47.3s）。

## 2026-12-24 · 本地 zip 导入按游戏名过滤 · 盘问决策（全按推荐）

用户请求：点击某个游戏跳出下载界面、可选从本地 zip 导入时，某路径下有很多游戏需要目测筛选，希望在弹出的文件对话框中把游戏名称加入过滤，当前目录只显示选定的游戏压缩包。带 `/grillme`。

| # | 决策 | 结论 |
|---|------|------|
| Q1 | 改动范围 | **A**：仅改「点击游戏 → 详情弹窗 → 导入本地 zip…」（`DetailDialog::doImportLocalZip`）；设置页「导入 zip 目录…」不改 |
| Q2 | 过滤依据 | **A**：当前游戏显示名（简中优先，`displayName()`） |
| Q3 | 匹配方式 | **A**：包含匹配 `*<游戏名>*.zip` |
| Q4 | 过滤器下拉项 | **A**：默认选中 `<游戏名> (*<游戏名>*.zip)` + 保留 `全部 zip (*.zip)` 可切换 |
| Q5 | 默认打开目录 | **A**：不指定，沿用上次目录 |
| Q6 | 校验逻辑 | **A**：不改变，选中包仍走 `installLocalZip`（CRC + 解压 + 可执行文件存在性） |

### 实现与验证（2026-12-24）
- `DetailDialog.h/.cpp`：新增 `static QString localZipFilter(const QString &gameName)`，返回 `<游戏名> (*<游戏名>*.zip);;全部 zip (*.zip)`，并剔除游戏名中的 `*?[]();` 元字符防止破坏过滤串；`doImportLocalZip()` 用 `m_game.displayName()` 生成过滤串、`getOpenFileName` 默认只显示名称含游戏名的 zip，可下拉切「全部 zip」，默认目录留空沿用上次目录；选中后校验逻辑不变（`installLocalZip`）。
- `--selftest` 新增「本地 zip 导入名称过滤」检查（含游戏名 + 全部 zip 兜底 + 特殊字符转义），failures=0（45.1s）。
- `README.md` / `ENGINEERING.md` 同步说明。

## 2026-12-24 · 程序图标（assets/app.ico）
- 用户选定「经典蓝窗」配色（命令行提示符 + 游戏手柄），并要求内容区用深色底板（预览转固定配色时一度写成浅色 `#f5f8ff`，用户指出中间发白不像 DOS，改为 `#111827` 深蓝黑 + 亮绿 `C:/>`）。
- `assets/app_icon.svg`（112×112 矢量源）+ `assets/app.ico`（16/32/48/64/128/256 六尺寸 PNG-ICO）+ `tools/gen_icon.cpp`（Qt6Svg 离线生成工具）。
- 接入：`assets/app.qrc` 编入 `:/app.ico`，`main.cpp` `app.setWindowIcon`；`assets/app.rc` 供 qmake `RC_FILE`，CMake 用 `file(WRITE)` 生成绝对路径 rc + windres 自定义命令编入 exe（规避含空格路径下 CMake 内置 rc 规则 `-I` 截断）。
- 验证：CMake 与 qmake 两套构建均成功；Python 核对两产物均完整嵌入 6/6 尺寸 PNG 数据；256×256 预览目视清晰无错位。

## 2026-12-28 · 整理工程用于上传 GitHub · 第一轮盘问决策

用户请求：整理本工程方便上传 GitHub，带 `/grillme`。

| # | 决策 | 结论 |
|---|------|------|
| Q1 | 上传范围 | **A**：纯源码仓库（源码、构建脚本、资源、文档、截图、LICENSE、.gitignore）；不含 build/dist/release 与运行时数据；7z 发布包改走 GitHub Releases 附件 |
| Q2 | git 初始化深度 | **B**：只整理文件，完全不碰 git（不 init、不 commit、不 push） |
| Q3 | 开源许可证 | **A**：MIT（版权 `© 2026 ferret@NJTech`），附 `THIRD_PARTY_NOTICES.md`（miniz 公有领域；Qt 与 DOSBox-X 分发边界） |
| Q4 | 本机路径与个人信息清理 | **A**：清理所有本机绝对路径与用户名；构建脚本改为「环境变量优先 + 自动探测常见安装位置 + 找不到给明确提示」，CMakeLists 去掉写死的默认前缀；**保留** `© 2026 ferret@NJTech` 版权声明；在文档中注明环境变量配置办法 |
| Q5 | README 面向 GitHub 改版 | **A**：保留中文，顶部加徽章与快速入口，截图保留，去本机路径示例 |
| Q6 | 附带文档与截图 | **A**：`ENGINEERING.md`、`docs/decisions.md`、`docs/screenshots/` 全部上传，decisions.md 中 2 处本机路径脱敏 |
| Q7 | GitHub Actions | **C**：加 CI 完成编译 + 自动打 7z + 上传 Artifact/Release |

### 第二轮盘问决策（除 Q2 外全按推荐）
| # | 决策 | 结论 |
|---|------|------|
| Q1 | CI 触发条件 | **A**：push main + pull_request + 手动 workflow_dispatch；打 `v*` tag 时额外发布 Release |
| Q2 | CI 打包产物 | **B**：只打便携包 `DosGameLauncher-win64-portable.7z`（不打源码包、不打 SHA256SUMS） |
| Q3 | CI 发布 targets | **A**：每次成功构建上传 workflow Artifact；打 `v*` tag 时同时创建 GitHub Release 并把 7z 作为附件 |
| Q4 | 本地已有产物处置 | **A**：只完善 `.gitignore` 全部忽略，本地文件一个都不删（含 `release/` 两个 7z 与测试包 `大航海时代2.zip`） |
| Q5 | 环境变量命名与探测 | **A**：沿用 `QT_DIR` / `MINGW_BIN` / `CMAKE_BIN`（CMake 另认 `CMAKE_PREFIX_PATH`），优先级「环境变量 → 常见安装路径探测 → PATH」；README 专节写明配置办法 |
| Q6 | README 徽章形式 | **A**：静态徽章（Qt 6.8.4 / Windows 10 / MIT 等），不写死 owner/repo，避免 fork 坏链 |
| Q7 | LICENSE 与第三方声明 | **A**：标准英文 MIT 原文 + `Copyright (c) 2026 ferret@NJTech`；`THIRD_PARTY_NOTICES.md` 列 miniz（Unlicense）、Qt 6（LGPL/GPL）、DOSBox-X（GPL-2.0+） |

### 第三轮盘问决策（全按推荐）
| # | 决策 | 结论 |
|---|------|------|
| Q1 | 「源码独立工程包」表述 | **A**：改为「从 GitHub 仓库 clone 源码编译」，删除 `release/DosGameLauncher-src-1.0.0.7z` 引用及「从源码包独立编译」小节；ENGINEERING 2.4 只保留便携包命令 |
| Q2 | CI 便携包附件命名 | **A**：带版本号 `DosGameLauncher-win64-portable-<tag>.7z` |
| Q3 | README 下载来源措辞 | **A**：改为「到本仓库 Releases 下载最新便携包」，去掉本地 `release/` 路径依赖 |

### 实现与验证（2026-12-28）
- 构建脚本：`CMakeLists.txt` 去掉写死 `CMAKE_PREFIX_PATH` 默认前缀与 windres HINTS，改认 `QT_DIR`/`CMAKE_PREFIX_PATH` 与 `MINGW_BIN`；`build.bat` / `qmake_build.bat` 改为「环境变量 → 常见安装路径探测 → PATH」，含 Ninja 定位与缺失明确报错；`DosGameLauncher.pro` 头部注释去本机路径。
- `.gitignore` 补全 `/release/`、`/debug/`、`*.7z`、`*.zip`、`/build_qmake/`、`/dist_qmake/`、`CMakeUserPresets.json`、`.qmake.stash`、`object_script.*` 等；本地文件一个未删。
- 新增 `LICENSE`（英文 MIT，`Copyright (c) 2026 ferret@NJTech`）、`THIRD_PARTY_NOTICES.md`（miniz / Qt 6 / DOSBox-X）、`.github/workflows/build.yml`（push main/master、PR、手动触发编译并传 Artifact；`v*` tag 发 Release 并附 `DosGameLauncher-win64-portable-<tag>.7z`；Qt 6.8.3 `win64_mingw` + `tools_mingw1310`）。
- 文档：`README.md` 加静态徽章、快速入口、下载专节、环境变量配置专节，改下载来源指 Releases，删「源码独立工程包」小节；`ENGINEERING.md` 2.2/2.3/2.4 去本机路径、只留便携包命令并说明 CI；`decisions.md` 本机路径脱敏。
- 验证：全仓待上传文件本机绝对路径残留 = 0（`ferret@NJTech` 版权按共识保留）；CMake/qmake 源码清单一致（差异仅 qmake 显式列 6 个 miniz 头文件）；`build.bat` 与 `qmake_build.bat` 均回归成功；模拟 `.gitignore` 待上传清单 76 个文件（纯源码/构建/资源/文档/CI/许可证，无构建产物与 zip/7z）。
- 未决风险：GitHub Actions 的 Windows Qt 环境未在本机实跑（首次推送后需关注 CI 结果）。

### 修复：GitHub Actions 链接失败 `__imp___argc`（2026-12-28）
- 现象：CI 链接 `DosGameLauncher.exe` 失败，`libQt6EntryPoint.a(qtentrypoint_win.cpp.obj): undefined reference to '__imp___argc'`，链接器用的是 `C:\mingw64\bin\g++.exe`（GCC 15.2.0，runner 预装 MSYS2 MinGW）。
- 根因：Qt 6.8.3 官方 `win64_mingw` 库由 MinGW 13.1.0（GCC 13.1.0）编译；`build.bat` 未显式指定 `MINGW_BIN` 时回退到 `where g++.exe`，命中 PATH 中 runner 预装的 GCC 15.2.0，CRT 符号不兼容导致链接失败。
- 修复：
  - `.github/workflows/build.yml` 新增「Locate Qt MinGW toolchain」步骤（从 `IQTA_TOOLS` 或 `qt-root-dir` 推导 Qt 配套 `Tools\mingw1310_64\bin`），并把 `MINGW_BIN` 显式传给 `build.bat`；
  - `build.bat` 新增基于 `QT_DIR` 推导 Qt 配套工具链的探测（`<QtRoot>\Tools\mingw1310_64\bin`），优先级高于 `C:\mingw64\bin` 与 PATH 兜底；`MINGW_BIN` 前置到 PATH 后 CMake 的 gcc/g++/windres 均命中同一套工具链。
- 验证：本地 `build.bat` 回归成功（CMake 配置/编译/链接/部署全通过）。

### 调整：CI 改用 njuFerret/qt6_mingw_build 的 Qt 6.8.4 + MinGW 13.1.0（2026-12-28）
- 用户要求：CI 所需 MinGW 与 Qt 从 `https://github.com/njuFerret/qt6_mingw_build` 的 `dev` 分支体系获得；参照该库 `libraries_version.txt` 与 `.github/workflows/build.yml`；该库 Qt 已更新到 6.8.6，但本项目固定 6.8.4；GitHub 下载走 `https://gh-proxy.org` 加速。
- 事实：`dev` 分支 `libraries_version.txt` 给出 `mingw=MinGW-x86_64-13.1.0-release-posix-seh-ucrt-rt_v11-rev1_fix2`、`mingw_link_prefix=https://github.com/njuFerret/actions/releases/download/deps`、`llvm=19.1.5`、`qt=6.8.6`；Release `qt-v6.8.4` 提供同源预编译包 `6.8.4_llvm-19.1.5_MinGW-x86_64-13.1.0-release-posix-seh-ucrt-rt_v11-rev1_fix2.7z`（286 MB，该 Qt 用同一套 MinGW 13.1.0 编译）。Qt 包解压顶层为 `6.8.4\qt`（本地 `D:\Dev\Qt\6.8.4\qt` 即此包）。
- 实现：`.github/workflows/build.yml` 移除 `jurplel/install-qt-action` 与 Qt 自带工具链定位步骤，改为「Fetch Qt 6.8.4 & MinGW 13.1.0 toolchain」：读 dev 分支 `libraries_version.txt` 解析 mingw/prefix/llvm，直连下载（校验 7z magic / 版本文件内容）MinGW 7z 与 `qt-v6.8.4` 预编译包，解压后探测 `6.8.4\qt\bin\qmake.exe` 与 `MinGW\bin\g++.exe`，写 `QT_DIR`/`MINGW_BIN` 供 `build.bat` 使用；附带复制 Qt 运行时 OpenSSL DLL（若存在）。Qt 版本固定 `6.8.4`，不跟随 dev 的 6.8.6。
- 后续调整：用户明确 CI 中不需要 gh-proxy 代理，已去掉 `GH_PROXY` 与代理/回退逻辑，改为纯直连下载（仍保留 7z magic 与版本文件校验）。
- 后续调整：用户要求不在 workflow 中固定版本，改为仿照 `libraries_version.txt` 的本地配置文件 `toolchain_version.txt`（`qt_repo`、`qt`、`llvm`、`mingw`、`mingw_link_prefix`），workflow 解析该文件构造下载 URL 与解压路径；以后升级 Qt / MinGW 只改此文件。README 补「CI 工具链版本配置」小节。
- 后续调整：将 `toolchain_version.txt` 移至 `.github/workflows/` 目录（与 workflow 同目录），同步更新 workflow 读取路径与 README 说明。
- 验证：Python 模拟版本解析与 URL 拼接，与 Release 实际资产完全一致；YAML 结构平平无 TAB/行尾空格；无本机路径残留。本地构建脚本未改。待推送后 CI 实跑验证。

### 需求盘问：编写详细开发文档 + Doxygen 源码注释（2026-12-29）
第一轮决策：
- Q1 载体：**A** 新建独立 `docs/DEVELOPMENT.md`，聚焦「技术原理 + 文件格式规范」，与 `ENGINEERING.md`（工程结构/构建/维护）分工、交叉引用不重复。
- Q2 范围：**A** 以「技术选型与实现原理 + 全部文件格式规范」为主干，辅以关键流程（启动链路、下载校验、安装、配置生成）的时序/数据流。
- Q3 文件格式颗粒度：**A** 字段级规范（字段名/类型/必填/取值/编码）+ 真实样例片段 + 读写时机与校验规则。
- Q4 呈现方式：**C** 文字 + Mermaid 图 + 源码定位（标注类/函数与文件，用类名/函数名而非行号，避免代码变动失效）。
- Q5 语言与读者：**A** 简体中文，面向维护者/二次开发者，术语保留英文原词；**补充受众：Qt 及 C++ 学习者**（需兼顾教学性，对 Qt/C++ 关键机制做适度解释）。
- Q6 交付：**A** 只写本地文件，不碰 git（由用户决定何时提交推送）。
- 新增需求：**在源代码中对函数用 Doxygen 风格注释，可直接生成文档**（待下一轮确定覆盖范围、配置与粒度）。
- 事实摸底：现有 `ENGINEERING.md` 663 行/20 章（1.1 技术栈表、第 16 节 12 类文件格式汇总表）；源码现为普通 `//` 英文注释、无 Doxygen 标记、无 Doxyfile。

第二轮决策（Doxygen 源码注释与教学性）：
- Q1 覆盖范围：**A** `src/` 全部头/源文件的公开类/结构体/枚举、公有方法、关键私有算法函数；`third_party/miniz` 不动。
- Q2 生成配置：**A** 新增根目录 `Doxyfile`（`OUTPUT_LANGUAGE = Chinese`、`GENERATE_HTML = YES`、UTF-8，排除 build/dist/third_party，输出到 `docs/doxygen/` 并加入 `.gitignore`），README/ENGINEERING 附一行生成命令。
- Q3 注释语言与粒度：**A** 中文注释，每函数含 `@brief` + 必要 `@param`/`@return`/`@note`/`@see`，类含 `@brief`。
- Q4 教学性内容：**A** 在 `docs/DEVELOPMENT.md` 设「Qt / C++ 关键机制速览」专章，结合本项目真实代码讲，供 Qt/C++ 学习者按需跳读。
- Q5 已有 `//` 注释：**A** 保留内容并升级为 Doxygen 标记（`/**`/`///`/`@brief`），必要时中文化。
- Q6 生成验证：**A** 用本机 Doxygen 实测生成；用户提供路径 `D:\Dev\doxygen\doxygen.exe`，版本 1.18.0。

实现与验证（2026-12-29）：
- 新增 `docs/DEVELOPMENT.md`（644 行）：技术总览与选型依据、9 节核心技术原理、15 节文件格式字段级规范（含真实样例/读写时机/校验）、5 张 Mermaid 时序/流程图、Qt/C++ 12 项机制速览、Doxygen 生成说明、源码索引；与 `ENGINEERING.md` 交叉引用不重复。
- `src/` 全部 22 个头文件 + 关键实现（`main.cpp`、`ZipUtil.cpp`、`ConfigGenerator.cpp`、`DownloadManager.cpp`、`ShortcutManager.cpp`、`Pinyin.cpp`、`SelfTest.cpp`、`Theme.cpp`）补中文 Doxygen 注释：151 个 `/** */` 块 + 211 条 `///` 成员注释；`third_party/miniz` 未动。
- 新增根目录 `Doxyfile`（Chinese/UTF-8/HTML-only，排除 build/dist/third_party，输出 `docs/doxygen/`）；`.gitignore` 忽略 `/docs/doxygen/` 与 `DoxygenLayout.xml*`；README 与 ENGINEERING 附生成命令与文档指引。
- 验证：`D:\Dev\doxygen\doxygen.exe Doxyfile` 实测生成 280 文件、零告警、中文首页标题正常；CMake 与 qmake 两套构建均回归通过；`docs/doxygen/` 已被 git 忽略。未碰 git（不 commit/push）。

