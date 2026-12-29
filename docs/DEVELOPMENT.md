# DosGameLauncher 开发文档

> 面向**维护者、二次开发者**，以及**学习 Qt 6 / C++ 的读者**。本文讲清「用什么技术、为什么这样选、每种文件是什么格式、关键流程怎么走」，并给出到源码类/函数的定位。
>
> 与其他文档的分工：
> - `README.md`：面向用户的使用说明与构建入口；
> - `ENGINEERING.md`：工程结构、构建脚本、目录树、扩展维护与故障排查；
> - **`docs/DEVELOPMENT.md`（本文）**：技术原理、文件格式字段级规范、关键流程时序、Qt/C++ 机制速览；
> - `docs/decisions.md`：逐轮需求盘问与设计决策留痕；
> - `THIRD_PARTY_NOTICES.md`：第三方组件与许可边界。
>
> 源码已按 **Doxygen** 风格注释，安装 Doxygen 后在项目根目录执行 `doxygen Doxyfile` 即可生成 HTML API 文档（见 [第 6 节](#6-doxygen-api-文档生成)）。

---

## 目录

- [1. 技术总览与选型依据](#1-技术总览与选型依据)
- [2. 核心技术原理](#2-核心技术原理)
- [3. 文件格式规范](#3-文件格式规范)
- [4. 关键流程时序](#4-关键流程时序)
- [5. Qt / C++ 关键机制速览](#5-qt--c-关键机制速览)
- [6. Doxygen API 文档生成](#6-doxygen-api-文档生成)
- [附录 A：源码索引](#附录-a源码索引)

---

## 1. 技术总览与选型依据

| 领域 | 选型 | 为什么这样选 / 约束 |
|---|---|---|
| 语言 | C++17 | Qt 6 原生语言；无虚拟机依赖，编译产物可直接绿色分发 |
| GUI | Qt 6.8.4 **Widgets**（Widgets / Network / Concurrent / Svg） | 桌面传统控件模型，适合网格卡片、自绘委托、模态进度框；未用 QML，避免额外运行时与部署复杂度 |
| 压缩与校验 | **miniz 3.0.2**（内置源码，`third_party/miniz/`） | 单文件、公有领域、零外部依赖；只用到 zip 读取、CRC32 与 Deflate/Store 解压。不支持 LZMA/BZip2/加密 zip |
| 模拟器 | **DOSBox-X**（运行时下载，不随源码分发） | 独立进程，以 `-conf` 传入生成的配置；GPL-2.0，仅子进程调用不链接，规避许可传染 |
| 平台 API | Win32：`DwmSetWindowAttribute`、`IShellLinkW`/`IPersistFile`、`GetShortPathNameW`、`WideCharToMultiByte`、`_wfopen` | Windows 10 专属能力：暗/亮标题栏、桌面快捷方式、8.3 短路径、GBK/GB2312 转码、Unicode 路径打开 zip |
| 构建 | CMake ≥ 3.21 + Ninja（主）；qmake（等价备用） | 两套工程文件共享同一份源码清单；`windeployqt` 部署 Qt 运行库成绿色目录 |
| 打包 | 7-Zip，`-t7z -mx=9` | 便携包压缩率高；发布包走 GitHub Releases，不入库 |
| CI | GitHub Actions（`.github/workflows/build.yml`） | 从 `njuFerret/qt6_mingw_build` 生态获取同源 Qt 6.8.4 + MinGW 13.1.0；版本集中在 `.github/workflows/toolchain_version.txt` |

**运行形态**：单进程桌面程序，无后台服务、无数据库、不写系统注册表（快捷方式由 COM 写 `.lnk` 文件）。所有可变状态位于程序目录 `data/` 下（缓存、游戏、存档、DOSBox-X 也在程序目录内，其中 `cache/`、`games/`、`shortcuts/` 可在设置中改指向）。

**最关键的三个工程约束**（贯穿全文）：
1. **相对路径显示**：程序目录内的绝对路径在界面中显示为相对路径（如 `cache`、`dosbox\dosbox-x.exe`），程序目录外显示完整原生路径 —— `AppPaths::displayPath`；
2. **全链路校验**：任何下载文件都经「大小 / SHA-256 / zip CRC32」校验，`.part` 原子落盘，绝不把半截文件当成功 —— `DownloadJob`、`ZipUtil::verifyArchive`、`DosBoxManager::verifyAndExtract`；
3. **中文路径兼容**：GBK/GB2312 编码转换、8.3 短路径、`_wfopen` + `mz_zip_reader_init_cfile`，确保中文游戏名与中文安装目录不炸。

---

## 2. 核心技术原理

### 2.1 应用骨架与对象模型

`main.cpp` 的 `main()` 建立 `QApplication`，设置组织/应用名与版本 `1.0.0`，装入资源图标 `:/app.ico`（来自 `assets/app.qrc`），调用 `CoInitializeEx` 初始化 COM（供快捷方式与 GBK 转码使用），设置 `Microsoft YaHei UI 9pt` 字体，再应用主题 `Theme::applyToApplication` 与标题栏过滤器 `Theme::installDarkTitleBars`。

随后按命令行参数分派运行模式：

| 参数 | 入口 | 说明 |
|---|---|---|
| 无参数 | `MainWindow::initialize` + `show` | 正常主窗口 |
| `--launch <identifier>` | `runLaunchMode` | 快捷方式直启：读缓存 → 载入安装表 → 启动 DOSBox-X → 阻塞等待退出 → `backupSaves`，不显示主窗口 |
| `--selftest` | `runSelfTest` | 无头自检，写 `selftest.log` |
| `--shot*`（开发辅助） | `main` 内联 | 定时抓取窗口/对话框 PNG 后退出，用于生成 `docs/screenshots/` |

核心业务对象采用**函数内 `static` 单例**（`MetadataStore::instance`、`InstallStore::instance`、`DownloadManager::instance`、`DosBoxManager::instance`、`CoverCache::instance`、`AppSettings::instance`），保证全局唯一且按需构造、线程安全（C++11 起保证）。对象间通信主要依赖 Qt 信号槽（如 `MetadataStore::reloaded`、`InstallStore::changed`、`DownloadManager::game*`）以及 `Theme::notifier()->changed()`。

### 2.2 网络下载与镜像回退

`DownloadJob`（`Net.{h,cpp}`）封装单个 URL 列表的顺序重试：

- 每个候选 URL 按 `QList<QUrl>` 顺序尝试，任一成功即停止；`Urls` 命名空间为每类资源编排「主加速地址 + 直连兜底」；
- 写盘目标是 `<dest>.part`（`m_part`），只有 HTTP 2xx 且字节数 > 0 时才 `QFile::rename(m_part, m_dest)` 原子提交，失败则删除 `.part` 并尝试下一个镜像 —— 因此缓存/游戏目录里永远不会出现「看似完整」的半截文件；
- `QNetworkAccessManager::setTransferTimeout(60000)` 防止连接僵死；`UserAgent` 为 `DosGameLauncher/1.0 (Qt)`；
- `progress(received, total)` 由 `readyRead` 与 `downloadProgress` 驱动，`total` 优先取 `ContentLengthHeader`。

下载源完整清单见 [3.15 节](#315-下载源与-url-编排)。

### 2.3 全链路校验体系

不同文件采用不同强度的校验，构成分层防线：

| 对象 | 校验方式 | 实现 |
|---|---|---|
| `games.json` / `meta.json` | JSON 解析 + 结构断言（`games` 对象/数组 ≥ 1000 条、≥ 90% 条目含关键字段） | `MetadataStore::validateGamesJson` / `validateMetaJson` |
| DOSBox-X 便携包 | **精确字节数** + **SHA-256**（固定值 `Urls::dosboxXSha256()`）+ **zip 全条目 CRC32** | `DosBoxManager::verifyAndExtract` |
| 游戏 zip | **zip 全条目 CRC32**（含逐条目解压时再次 CRC） | `ZipUtil::verifyArchive` + `ZipUtil::extractAll` |
| 封面图 | 解码成功即视为有效（QImage/QImageReader） | `CoverCache::processQueue` |

`ZipUtil`（`ZipUtil.cpp`）是 miniz 的封装，三个设计要点：
1. **Unicode 路径**：miniz 自带文件助手用窄 `fopen()`，中文路径会失败；这里统一用 `_wfopen(utf16, L"rb")` 打开，再交给 `mz_zip_reader_init_cfile` 通过 `FILE*` 读取；
2. **流式解压 + Unicode 目标**：`mz_zip_reader_extract_to_callback` 配合 `writeFileCallback` 写 `QFile`，目标路径同样支持中文，且解压过程中 miniz 逐条校验 CRC32；
3. **路径穿越防护**：`safeRelativePath` 拒绝绝对路径、`..`、含 `:` 的条目，防止 zip 解压越界（Zip Slip）。

### 2.4 字符编码与中文路径处理

这是本项目最容易踩坑的部分，涉及四套机制：

| 场景 | 机制 | 实现 |
|---|---|---|
| 界面/配置文本 | UTF-8（QString 内部 UTF-16，落盘 `toUtf8()`） | `ConfigGenerator::writeConf`、`InstallStore::save` |
| 拼音首字母检索 | `WideCharToMultiByte(936)` 转 GBK，再用 GB2312 一级汉字按拼音排序的**边界表**映射首字母 | `Pinyin.cpp` 的 `pinyinInitials`、`kBounds`、`kLetters` |
| 传给 DOSBox-X 的中文路径 | `GetShortPathNameW` 转 8.3 短路径（仅当路径含非 ASCII 时），失败则退回原路径 | `AppPaths::shortPath` |
| 中文 zip 文件名 | `_wfopen` 宽字符打开 | `ZipUtil::openZipFile` |

`pinyinInitials` 的边界法原理：GB2312 一级汉字（区位 `0xB0A1`–`0xD7F9`）按拼音字母序排列，`kBounds` 给出每个首字母区间的起始码，`kLetters`（缺 `i/u/v`）给出对应字母；把 UTF-16 转成 GBK 双字节码后二分/顺序查表即可得首字母，ASCII 字母数字保留小写，其余字符跳过。无需任何第三方拼音库。

### 2.5 DOSBox-X 配置合成与 autoexec 改写

`ConfigGenerator`（`ConfigGenerator.cpp`）是启动环节的核心，输入优先级为：

```
内置基线 kBaseConf (sdl/dosbox/cpu/mixer/render/midi/sblaster/gus/speaker/joystick/serial/dos/ipx)
   ↓ 合并（除 sdl / autoexec 外全部覆盖）
游戏自带 .jsdos/dosbox.conf（bundle 配置）
   ↓ 应用显示选项（全局 settings.ini [display] + per-game overrides.json）
最终 data/confs/<ascii>.conf
```

关键函数与规则：
- `parseConf` / `setKey` / `getKey`：轻量 INI 解析，节名与键名转小写，保留节顺序与键值对顺序，`[autoexec]` 单独保存为行列表；
- `bundleConfPath`：依次探测 `.jsdos/dosbox.conf`、`.jsdos/DOSBOX.CONF`、`.JSDOS/dosbox.conf`；
- `optionsFor`：全局 `DisplayOptions` 叠加 `overrides.json` 中该游戏的覆盖字段（`saveOverride` / `clearOverride` / `hasOverride` 管理覆盖项）；
- `defaultAutoexec`：无 bundle autoexec 时生成 —— `mount c "<gameRoot>"` → `c:` → 若有 CD 镜像（`g.img` 或根目录 `*.iso`/`*.cue`）则 `imgmount d "<iso>" -t iso` → 若 `g.floppy` 为 `a`/`b` 且根目录有 `*.img`/`*.ima` 则 `imgmount <a|b> ... -t floppy` → 执行 `g.executable`/`ig.executable` → `exit`；
- `rewriteAutoexec`：有 bundle autoexec 时重写路径 —— 用 `tokenizeLine` 处理引号，把 `mount`/`imgmount` 中的相对路径与 `./` 前缀按大小写不敏感解析到 `gameRoot` 下的真实绝对路径（`resolveCaseInsensitive`），并确保末尾有 `exit`；
- `buildConf` 输出头部两行 `#` 注释（生成器标识与 bundle 来源），随后各节 `key=value`，最后 `[autoexec]`；
- `writeConf` 以 UTF-8 写入 `data/confs/<ascii>.conf`；
- 用户可在 `ConfEditDialog` 编辑并保存为自定义配置（`InstallStore::setCustomConf(id, true)`），此后 `DosBoxManager::launch` 不再覆盖该文件；还原默认则清除 `customConf` 标志。

### 2.6 并发与线程模型

为避免网络/解压阻塞 UI，同时保持代码简单，采用「`QtConcurrent::run` + `QFutureWatcher` + 嵌套 `QEventLoop`」模式：

- `DownloadManager::startGame`：下载在主线程由 `DownloadJob` 异步进行；下载完成后用 `QtConcurrent::run` 在线程池执行 `extractAndPrepare`（校验 + 解压 + 找可执行文件），`QFutureWatcher<ExtractResult>::finished` 回到主线程 `commitInstall`；
- `DosBoxManager::downloadAndInstall`：SHA-256 + CRC + 解压同样放到 `QtConcurrent::run`，主 UI 线程通过 `QEventLoop::exec()` 等待 `QFutureWatcher`；
- `runLaunchMode`：`QProcess::finished` 信号触发 `backupSaves` 并 `loop.quit()`。

`extractAndPrepare` 刻意不触碰共享 UI 状态（只读写文件与 `InstallStore` 的静态计算），故可安全在 worker 线程调用；`commitInstall` 回到主线程执行 `markInstalled` + `recordManifest` 并发射 `changed()`。

### 2.7 主题、QSS 与 DWM 标题栏

`Theme`（`Theme.{h,cpp}`）管理 `Mode::Dark` / `Mode::Light` 双主题：
- `palette(Mode)` 返回 `Palette` 结构（背景、面板、卡片、强调、状态芯片、角标等几十个 `QColor`），供 QSS 与自绘委托 `GameCardDelegate` 共用，保证视觉一致；
- `styleSheet(Mode)` 生成 QSS，`applyToApplication` 应用到 `QApplication`；
- `applyDarkTitleBar` 用 `DwmSetWindowAttribute`（`DWMWA_USE_IMMERSIVE_DARK_MODE`）设置原生标题栏深浅色，`installDarkTitleBars` 安装全局事件过滤器覆盖所有顶层窗口，`refreshTitleBars` 在主题切换后重刷；
- `Notifier::changed()` 通知自绘网格重绘。

light 主题参考 Qt Creator Light 2024 风格，强调色 `#4c8dff`。主题选择存于 `settings.ini [ui] theme`（`dark` 为默认并移除键保持 ini 干净）。

### 2.8 Win32 COM 快捷方式与 PNG-ICO 生成

`ShortcutManager`（`ShortcutManager.cpp`）：
- `createShortcut`：`CoCreateInstance(CLSID_ShellLink, ..., IID_IShellLinkW)` 创建 `IShellLinkW`，设置目标 exe、参数 `--launch "<identifier>"`、工作目录、描述与图标位置，再 `QueryInterface(IID_IPersistFile)` 调 `pf->Save(<游戏名>.lnk, TRUE)` 落盘；全程 UTF-16 宽字符，支持中文游戏名；
- `ensureIcon`：取封面图（无则 `placeholderIcon` 生成渐变占位图），方形裁剪后缩放为 256/64/48/32/16 五个尺寸，由 `writeIco` 打包为 **PNG-ICO**（Vista 起支持，ICO 目录项 `biBitCount=32`、数据为 PNG 编码），输出 `data/icons/<ascii>.ico`；
- `lnkFileName`：`<sanitizeName(游戏名)>.lnk`。

### 2.9 封面缓存与懒加载

`CoverCache`（`CoverCache.{h,cpp}`）采用「内存 + 磁盘」两级缓存与懒加载队列：
- `keyFor`：优先用 `g.coverImage`（`images.dos.lol/<hash>.webp` 的 hash）；否则用 `repo_<md5(identifier)前16位>_<coverFilename>` 指向仓库 `img/` 目录；
- `coverPixmap(g, size)` 先查内存，再查磁盘 `cache/covers/<key>`；未命中时 `request` 入队并 `processQueue` 限制 `kMaxConcurrent = 4` 并发下载，立即返回 `placeholder` 渐变占位图；下载解码成功后发 `coverReady(key)` 触发界面刷新；
- `scaledCover` 用 `KeepAspectRatioByExpanding` 居中裁切填满卡片封面区；失败 key 记入 `m_failed` 避免反复重试。

---

## 3. 文件格式规范

### 3.1 磁盘文件全景

```
<程序目录>/
├── DosGameLauncher.exe          # 主程序（含内嵌 app.ico 资源）
├── settings? 不在此 —— 见 data/settings.ini
├── selftest.log                 # --selftest 输出（UTF-8）
├── data/
│   ├── settings.ini             # QSettings 持久化配置
│   ├── install.json             # 已安装游戏索引
│   ├── overrides.json           # 每游戏显示选项覆盖
│   ├── confs/<ascii>.conf       # 每游戏 DOSBox-X 配置
│   ├── icons/<ascii>.ico        # 每游戏快捷方式图标（PNG-ICO）
│   └── manifests/<ascii>.json   # 安装基线文件清单（存档检测用）
├── cache/                       # 可在设置中改指向
│   ├── games.json               # 仓库游戏元数据
│   ├── meta.json                # 简介/封面/下载映射
│   ├── covers/<key>             # 封面原图（webp/png）
│   ├── tmp/<binaryJsDos>        # 临时下载（.part 原子提交）
│   └── zips/<binaryJsDos>       # 保留的游戏 zip（默认开启）
├── games/<ascii>/               # 游戏解压目录（可在设置中改指向）
├── saves/<sanitizeName(id)>/    # 存档副本（保持游戏内相对路径）
├── dosbox/dosbox-x.exe          # 运行时下载的 DOSBox-X
└── shortcuts/                   # 可在设置中改指向，默认桌面
```

其中 `<ascii>` = `InstallStore::asciiDirName(identifier)` = `"g" + MD5(identifier UTF-8).hex().left(10)`，ASCII 安装目录避免 DOSBox-X 中文路径问题。

### 3.2 `data/settings.ini`

Qt `QSettings(IniFormat)` 写出，键名含 `/` 分段（`section/key`）：

| 键 | 类型 | 默认 | 说明 |
|---|---|---|---|
| `paths/cache` | string | 空（→ `<app>/cache`） | 缓存目录 |
| `paths/games` | string | 空（→ `<app>/games`） | 游戏安装目录 |
| `paths/shortcuts` | string | 空（→ 桌面） | 快捷方式输出目录 |
| `paths/dosbox` | string | 空（→ `<app>/dosbox/dosbox-x.exe`） | DOSBox-X 可执行文件路径 |
| `display/fullscreen` | bool | `false` | 全屏 |
| `display/aspect` | bool | `true` | 保持宽高比 |
| `display/autolock` | bool | `true` | 鼠标自动锁定 |
| `display/sound` | bool | `true` | 音效开关（映射到 `mixer/nosound`） |
| `display/cycles` | string | `"auto"` | CPU 速度（DOSBox `cycles`） |
| `display/memsize` | int | `0` | 内存 MB，`0` = 沿用 bundle/基线默认 16 |
| `display/windowResolution` | string | `"1024x768"` | 窗口分辨率 |
| `download/keepZips` | bool | `true` | 是否保留下载的游戏 zip |
| `ui/theme` | string | `dark`（默认时**移除键**） | `dark` / `light` |
| `pins/games` | QStringList | 空（移除键） | 置顶游戏的 identifier 列表 |

写入方：`AppSettings`（`AppPaths.cpp`）。示例片段：

```ini
[display]
aspect=true
autolock=true
cycles=auto
fullscreen=false
memsize=0
sound=true
windowResolution=1024x768

[download]
keepZips=true

[paths]
games=games

[pins]
games=diablo, Chinese Paladin
```

### 3.3 `cache/games.json`（仓库元数据）

来源：`https://raw.githubusercontent.com/rwv/chinese-dos-games/master/games.json`（经 `gh-proxy.org` 加速，直连兜底）。根为对象 `{"games": {<identifier>: {...}}}`，**按文件文本中 `"identifier"` 出现顺序保留仓库原顺序**（`MetadataStore::loadFromCache` 用字节扫描提取顺序，因为 `QJsonObject` 无序）。

单个游戏条目字段（映射到 `Game`）：

| 字段 | 类型 | 必填 | 映射到 `Game` | 说明 |
|---|---|---|---|---|
| `identifier` | string | ✓ | `identifier` | 唯一标识 |
| `name` | object | | `nameZh`/`nameHant`/`nameEn` | 子键 `zh-Hans`、`zh-Hant`、`en`；`nameZh` 空则取 `identifier` |
| `executable` | string | ✓ | `executable` | 启动程序名（可能无扩展名） |
| `type` | string | | `type` | 如 `ACT`/`RPG`/`SIM`；`Game::typeLabel` 映射中文 |
| `releaseYear` | int | | `year` | 发行年份 |
| `filesize` | number | | `filesize` | 字节数，`Game::sizeText` 格式化 |
| `coverFilename` | string | | `coverFilename` | 仓库 `img/<identifier>/` 下封面文件名 |
| `img` | string | | `img` | 包内 CD 镜像相对路径（iso/cue） |
| `cdrom` | string | | `cdrom` | `"no"` 或空 |
| `floppy` | string | | `floppy` | `"a"` / `"b"` / `"no"` |
| `keymaps` | object | | `keymaps` | 键→说明，拼成 `"键：说明"` 列表 |
| `cheats` | object | | `cheats` | 键→说明，拼成 `"键 → 说明"` 列表 |

**校验规则**（`validateGamesJson`）：合法 JSON 对象；`games` 为对象且条目数 ≥ 1000；至少 90% 条目同时含非空 `identifier` 与 `executable`。

### 3.4 `cache/meta.json`（简介/封面/下载地址）

来源：`https://api.dos.lol/v1/games`（备用 `https://api-workers.dos.lol/v1/games`）。根为对象 `{"games": [ ... ]}`（**数组**，与 games.json 的 object 不同）。

单个数组元素字段：

| 字段 | 类型 | 必填 | 映射到 `Game` | 说明 |
|---|---|---|---|---|
| `identifier` | string | ✓ | 关联键 | 与 games.json 合并的主键 |
| `image` | string | | `coverImage` | `images.dos.lol/<hash>.webp` 的 hash |
| `binary_jsdos` | string | ✓ | `binaryJsDos` | `binary.dos.lol/<hash>.zip` 的 hash，即下载 zip 文件名 |
| `description` | object | | `description` | 取 `zh-Hans` 子键的简介文本 |

**校验规则**（`validateMetaJson`）：合法 JSON 对象；`games` 为数组且长度 ≥ 1000；至少 90% 条目含非空 `identifier` 与 `binary_jsdos`。meta.json 可选，缺失时仍可显示游戏（无简介/封面/在线下载，仅能本地导入 zip）。

### 3.5 `data/install.json`

`InstallStore::save` 写出（`Indented` JSON）。根为对象，键为 `identifier`，值为：

| 字段 | 类型 | 说明 |
|---|---|---|
| `dirName` | string | 游戏解压目录名（通常 `<ascii>`） |
| `rootRel` | string | DOSBox 应挂载为 C: 的子目录（相对 `dirName`，`"."` = 根目录） |
| `executable` | string | 实际找到的可执行文件名 |
| `sizeBytes` | number(double) | 安装后总字节数 |
| `installedAt` | number(double) | 安装时间戳（毫秒，Unix epoch） |
| `customConf` | bool | 是否使用用户自定义 conf |

`load()` 会丢弃磁盘目录已不存在的条目。示例：

```json
{
  "diablo": {
    "dirName": "g1a2b3c4d5",
    "rootRel": ".",
    "executable": "DIABLO.EXE",
    "sizeBytes": 12345678.0,
    "installedAt": 1767000000000.0,
    "customConf": false
  }
}
```

### 3.6 `data/overrides.json`

`ConfigGenerator::saveOverride` 写出（`Indented` JSON）。根为对象，键为 `identifier`，值为 `DisplayOptions` 的 7 个字段（与 [3.2 节](#32-datasettingsini) `display/*` 同名）：`fullscreen`、`aspect`、`autolock`、`sound`、`cycles`、`memsize`、`windowResolution`。`optionsFor` 只在键存在时覆盖对应全局值。

### 3.7 `data/manifests/<ascii>.json`

`InstallStore::recordManifest` 在安装成功后立即写出（`Compact` JSON）。根为对象，键为游戏根目录内的**相对文件路径**（跳过 `.jsdos/`），值为二元数组 `[sizeBytes, mtimeMs]`（`mtimeMs` 为 `QFileInfo::lastModified().toMSecsSinceEpoch()`）：

```json
{"SAVE.DAT":[2048,1767000000000.0],"DIABLO.EXE":[1048576,1767000000000.0]}
```

`backupSaves` 退出游戏时遍历当前文件，与基线比较：尺寸与 mtime 均相同视为未变，否则复制新/改文件到 `saves/<sanitizeName(id)>/<相对路径>` —— 从而只备份真正产生的存档，不带走整个游戏目录。

### 3.8 `data/confs/<ascii>.conf`（DOSBox-X 配置）

`ConfigGenerator::buildConf` 生成，UTF-8，结构为：两行 `#` 注释 + 若干 `[节]` 的 `key=value` + `[autoexec]` 命令列表。基线含 `[sdl] [dosbox] [cpu] [mixer] [render] [midi] [sblaster] [gus] [speaker] [joystick] [serial] [dos] [ipx]`，再叠加 bundle 配置与显示选项。示例（节选）：

```ini
# Generated by Chinese DOS Launcher for: <identifier>
# Source bundle config: (none)

[sdl]
autolock=true
fullscreen=false
windowresolution=1024x768
output=default
waitonerror=false

[dosbox]
machine=svga_s3
captures=<gameRoot>\captures
memsize=16

[cpu]
cycles=auto

[render]
aspect=true
scaler=none

[mixer]
nosound=false

[autoexec]
mount c "<gameRoot>"
c:
imgmount d "<gameRoot>\GAME.iso" -t iso
DIABLO.EXE
exit
```

`[autoexec]` 的具体内容取决于是否有 bundle 配置（见 [2.5 节](#25-dosbox-x-配置合成与-autoexec-改写)）。用户自编辑后 `customConf=true` 不再被覆盖。

### 3.9 `data/icons/<ascii>.ico`（PNG-ICO 二进制结构）

`ShortcutManager.cpp` 的 `writeIco` 手工构造，Little-Endian，含 256/64/48/32/16 五个 PNG 条目：

| 偏移 | 字段 | 值/说明 |
|---|---|---|
| 0 | `reserved` (uint16) | `0` |
| 2 | `type` (uint16) | `1`（图标） |
| 4 | `count` (uint16) | 条目数（通常 5） |
| 6 | 目录项 × N | 每项 16 字节：宽(uint8, ≥256 记 0)、高(uint8, ≥256 记 0)、颜色数(0)、保留(0)、平面数(uint16=1)、位深(uint16=32)、数据大小(uint32)、数据偏移(uint32) |
| 6+16N | PNG 数据 × N | 每条目为完整 PNG（`QImage::save(..., "PNG")`） |

### 3.10 `<游戏名>.lnk`（Windows 快捷方式）

COM `IShellLinkW` 写出的标准 Shell Link 二进制文件（`.lnk`），由 Windows 管理，本程序只设置：目标 = 本 exe、参数 = `--launch "<identifier>"`、工作目录 = 程序目录、图标 = `data/icons/<ascii>.ico` 索引 0、描述 = `"启动中文 DOS 游戏：<游戏名>"`。文件名由 `ShortcutManager::lnkFileName` 给出（`<sanitizeName(游戏名)>.lnk`）。

### 3.11 游戏包 zip 与解压目录布局

下载的游戏 zip 文件名即 `binary_jsdos`（如 `<hash>.zip`），来源 `binary.dos.lol/<binary_jsdos>`。解压到 `games/<ascii>/`，随后 `DownloadManager::findExecutable` 定位可执行文件：

1. 按 `g.executable` 精确 / 大小写不敏感匹配，补 `.EXE`/`.COM`/`.BAT` 后缀，递归子目录找；
2. 兜底：根目录任意可执行文件，优先 `PLAY`/`START`/`RUNME`/`GAME`/`MAIN` 命名，再递归（跳过 `.jsdos/`）。

找到的相对目录记为 `InstalledGame::rootRel`（挂载点）。包内若含 `.jsdos/dosbox.conf`，作为 bundle 配置参与 [2.5 节](#25-dosbox-x-配置合成与-autoexec-改写) 的合并。

保留 zip 时由 `finishTempZip` 移到 `cache/zips/<下载文件名>`（跨卷则复制）；`importZipDirectory` 按 `<binary_jsdos>` 或 `<identifier>.zip` 两种命名把目录中的 zip 匹配回游戏。

### 3.12 `saves/<sanitizeName(identifier)>/...`

存档副本目录，保留游戏根目录内的相对路径结构（由 `backupSaves` 按 [3.7 节](#37-datamanifestsasciijson) 的清单差量复制）。`InstallStore::sanitizeName` 替换 `<>:"\/|?*` 与控制字符为 `_`，去掉尾部 `.`/空格，空则 `game`。

### 3.13 `selftest.log`

`--selftest` 写出的 UTF-8 自检日志，记录元数据、zip、配置、DOSBox-X 等全链路检查项结果。

### 3.14 CI 工具链版本文件 `.github/workflows/toolchain_version.txt`

`key=value` 格式（仿 `njuFerret/qt6_mingw_build` 的 `libraries_version.txt`），CI 的 `build.yml` 解析它来拼接下载 URL 与解压路径，不在 workflow 中写死版本：

| 键 | 当前值 | 用途 |
|---|---|---|
| `qt_repo` | `njuFerret/qt6_mingw_build` | Qt 预编译包所在仓库 |
| `qt` | `6.8.4` | Qt 版本（决定 Release tag `qt-v<qt>` 与解压顶层 `<qt>/qt`） |
| `llvm` | `19.1.5` | Qt 包名中的 LLVM 版本片段 |
| `mingw` | `MinGW-x86_64-13.1.0-release-posix-seh-ucrt-rt_v11-rev1_fix2` | MinGW 包名与 Qt 包名后缀 |
| `mingw_link_prefix` | `https://github.com/njuFerret/actions/releases/download/deps` | MinGW 下载地址前缀 |

拼接规则：
- MinGW：`<mingw_link_prefix>/<mingw>.7z`
- Qt：`https://github.com/<qt_repo>/releases/download/qt-v<qt>/<qt>_llvm-<llvm>_<mingw>.7z`
- Qt 解压顶层：`<work>/<qt>/qt`

### 3.15 下载源与 URL 编排

`Urls` 命名空间（`Net.cpp`）统一编排，均采用「加速/主地址优先，直连/备用地址兜底」：

| 资源 | 主地址 | 备用地址 |
|---|---|---|
| `gamesJson` | `https://gh-proxy.org/https://raw.githubusercontent.com/rwv/chinese-dos-games/master/games.json` | 去掉 `gh-proxy.org/` 前缀的直连 |
| `metaJson` | `https://api.dos.lol/v1/games` | `https://api-workers.dos.lol/v1/games` |
| `cover(image)` | `https://images.dos.lol/<image>` | `https://0.images.dos.lol/<image>` |
| `coverFromRepo(id, file)` | `gh-proxy.org` + `raw.githubusercontent.com/rwv/chinese-dos-games/master/img/<id>/<file>` | 直连 |
| `gameZip(binaryJsDos)` | `https://binary.dos.lol/<binaryJsDos>` | `https://0.binary.dos.lol/...`、`https://1.binary.dos.lol/...` |
| `dosboxX` | `gh-proxy.org` + `github.com/joncampbell123/dosbox-x/releases/download/dosbox-x-v2026.12.01/dosbox-x-mingw64-2026.12.01-portable.zip` | 直连 |

DOSBox-X 便携包的固定校验值：`size = 46646768` 字节，`SHA-256 = a4d49ae9807bd09e0672a1687c4291486f778a8f2330d25486e921dbbd79d87f`；解压时优先 `mingw-build/mingw-sdl2/` 子目录，失败回退 `mingw-build/mingw/`，产物为 `<app>/dosbox/dosbox-x.exe`。

> 注：CI 的 GitHub 下载为**纯直连**（不使用 gh-proxy，见 `.github/workflows/build.yml`）；上表 gh-proxy 仅指**程序运行时**的下载编排。

---

## 4. 关键流程时序

### 4.1 首次启动与元数据就绪

```mermaid
flowchart TD
    A[main / MainWindow::initialize] --> B{FirstRunDialog::ensureMetadata<br/>cache/games.json 有效?}
    B -- 是 --> C[MetadataStore::loadFromCache]
    B -- 否 --> D[FirstRunDialog: 下载或本地导入 games.json]
    D --> E[MetadataFetcher::fetch / importLocal<br/>validateGamesJson + validateMetaJson]
    E --> C
    C --> F[InstallStore::load<br/>载入已安装索引]
    F --> G[MainWindow::rebuildList<br/>置顶 → 已安装 → 其他]
```

### 4.2 点击游戏 → 下载 → 校验 → 安装 → 启动

```mermaid
sequenceDiagram
    actor U as 用户
    participant D as DetailDialog
    participant DM as DownloadManager
    participant NJ as DownloadJob
    participant WT as QtConcurrent 工作线程
    participant IS as InstallStore
    participant DBX as DosBoxManager

    U->>D: 点击未安装游戏
    D->>DM: startGame(Game)
    DM->>NJ: start(Urls::gameZip, cache/tmp/<binaryJsDos>)
    NJ-->>DM: progress / finished(true)
    Note over NJ: .part 原子 rename 后提交
    DM->>WT: extractAndPrepare(g, tmpZip)
    Note over WT: ZipUtil::verifyArchive (CRC)<br/>extractAll → findExecutable → 统计大小
    WT-->>DM: ExtractResult
    DM->>IS: commitInstall → markInstalled + recordManifest
    DM->>DM: finishTempZip (保留到 cache/zips)
    DM-->>D: gameFinished(id, true)
    U->>D: 点击「启动」
    D->>DBX: launch(identifier)
    Note over DBX: ConfigGenerator::writeConf<br/>startDosbox(-noconsole -conf <shortConf>)
    DBX-->>D: QProcess*
```

### 4.3 快捷方式直启与存档备份

```mermaid
flowchart LR
    A[桌面 .lnk<br/>--launch identifier] --> B[runLaunchMode]
    B --> C[MetadataStore::loadFromCache]
    C --> D[InstallStore::load + isInstalled]
    D --> E[DosBoxManager::ensureInstalled / launch]
    E --> F[QProcess 运行 DOSBox-X]
    F --> G[QProcess::finished]
    G --> H[InstallStore::backupSaves<br/>按 manifest 差量复制到 saves/]
```

### 4.4 配置生成决策流

```mermaid
flowchart TD
    A[buildConf] --> B[解析内置 kBaseConf]
    B --> C{存在 .jsdos/dosbox.conf?}
    C -- 是 --> D[合并除 sdl/autoexec 外的所有节]
    C -- 否 --> E[保持基线]
    D --> F[optionsFor: 全局 settings.ini + overrides.json]
    E --> F
    F --> G[应用显示选项到 sdl/render/mixer/cpu/dosbox]
    G --> H{bundle 含非空 autoexec?}
    H -- 是 --> I[rewriteAutoexec 重写相对路径 + 补 exit]
    H -- 否 --> J[defaultAutoexec 生成 mount/imgmount/exe/exit]
    I --> K[输出 data/confs/&lt;ascii&gt;.conf]
    J --> K
```

### 4.5 本地 zip 导入与名称匹配

```mermaid
flowchart TD
    A[选择 zip 目录] --> B[importZipDirectory 列出 *.zip]
    B --> C[建立索引: binary_jsdos / identifier.zip → Game]
    C --> D[逐个 zip: 先按 binary_jsdos 匹配, 再按 identifier.zip]
    D --> E{匹配到游戏?}
    E -- 否 --> F[unmatched]
    E -- 是 --> G{本轮已处理过该游戏?}
    G -- 是 --> H[duplicates]
    G -- 否 --> I[installLocalZip → extractAndPrepare + commitInstall]
    I --> J[imported / failed]
```

> 单游戏详情对话框的「导入本地 zip」由 `DetailDialog::localZipFilter(gameName)` 生成 `"<游戏名> (*<游戏名>*.zip);;全部 zip (*.zip)"` 过滤器，先按游戏名缩小选择范围，导入校验逻辑与 `installLocalZip` 一致（`DetailDialog::doImportLocalZip`）。

---

## 5. Qt / C++ 关键机制速览

本章为 **Qt 6 / C++ 学习者**准备，每个机制都对应本项目里的真实用法，便于对照源码理解。

### 5.1 信号与槽（Signal / Slot）

Qt 的对象通信机制，编译期由 moc（`Q_OBJECT` 宏）生成元对象代码。发送方 `emit` 信号，接收方槽函数或 lambda 被自动调用，可同线程直连或跨线程排队（`Qt::QueuedConnection`）。

本项目示例：`DownloadManager` 声明 `gameStarted` / `gameProgress` / `gameStage` / `gameFinished`，`DetailDialog` 连接它们刷新进度条；`InstallStore::changed` 通知 `MainWindow::onStoreChanged` 重建网格；`CoverCache::coverReady` 通知界面换图。

```cpp
connect(t.job, &DownloadJob::progress, this, [this, id](qint64 recv, qint64 total) {
    //  recv / total 来自信号参数，lambda 捕获 id 区分游戏
});
```

### 5.2 QObject 父子与内存管理

`QObject` 构造时可传 `parent`，父对象析构时自动 `delete` 所有子对象（Qt 对象树）。因此 UI 里 `new QLabel(this)` 通常无需手动释放；而 `QProcess *proc = new QProcess()` 不设 parent 时由调用方 `delete`（见 `DosBoxManager::launch` 的注释「caller takes ownership」）。`QPointer`/`deleteLater()` 用于在事件循环安全延迟删除（如 `m_reply->deleteLater()`）。

### 5.3 函数内 static 单例

```cpp
InstallStore &InstallStore::instance() {
    static InstallStore s;
    return s;
}
```

C++11 起保证局部静态变量**线程安全地只初始化一次**，且程序退出时按逆序析构。项目所有核心管理器都用此写法，避免全局静态初始化顺序问题。私有构造函数防止外部实例化。

### 5.4 QSettings

跨平台持久化键值配置，`QSettings(file, QSettings::IniFormat)` 直接读写 INI 文件；`setValue` / `value(key, 默认值)` / `remove` / `sync`。`AppSettings` 每次读写都构造一个局部 `QSettings`，不长期持有，保证与外部修改同步，也简化生命周期。

### 5.5 QNetworkAccessManager 与异步网络

`QNetworkAccessManager::get(QNetworkRequest)` 立即返回 `QNetworkReply*`，不阻塞；通过 `readyRead`、`finished`、`metaDataChanged`、`downloadProgress` 信号驱动状态机。`DownloadJob::startNext` 是典型的「失败自动尝试下一个 URL」状态机，配合 `.part` 临时文件实现原子落盘。

### 5.6 QtConcurrent / QFutureWatcher / 嵌套事件循环

- `QtConcurrent::run(callable)` 把耗时计算（校验 + 解压）丢进全局线程池，返回 `QFuture<T>`；
- `QFutureWatcher<T>` 把完成事件转成信号，可在主线程 `connect` 处理结果；
- 在需要「同步等待但保持 UI 响应」的场景（如 `downloadAndInstall`），用局部 `QEventLoop loop` + `connect(..., [&]{ loop.quit(); })` + `loop.exec()`，让事件循环继续处理信号，直到完成才返回。学习时需注意避免在事件循环重入时操作同一状态。

### 5.7 QString / QByteArray / 编码

- `QString` 内部 UTF-16，是 Qt 的文本类型；`QByteArray` 是原始字节；
- 磁盘文本统一 `QString::toUtf8()` / `QString::fromUtf8()`；
- 与 Win32 / GBK 互转用 `WideCharToMultiByte(936, ...)`（`Pinyin.cpp`），宽字符路径用 `reinterpret_cast<const wchar_t*>(native.utf16())`；
- `QStringLiteral("...")` 在编译期生成 UTF-16 字面量，避免运行时转换开销，项目中普遍使用。

### 5.8 QListWidget + QStyledItemDelegate 自绘

`MainWindow` 用 `QListWidget` 展示游戏网格，但由 `GameCardDelegate` 继承 `QStyledItemDelegate` 重写 `paint()` / `sizeHint()` 自绘卡片（封面、标题、状态芯片、置顶角标、下载进度覆盖层）。`paint` 从 `Theme::pal()` 取色，随 dark/light 主题变化；卡片尺寸常量 `kItemW=186`、`kItemH=250`、`kCoverH=132`。自绘代理是把「模型数据」与「视觉呈现」解耦的典型 Qt 模式。

### 5.9 QSS 与调色板

`Theme::styleSheet(Mode)` 生成 Qt 样式表（类似 CSS 的 `QPushButton { ... }`），`QApplication::setStyleSheet` 全局生效；而不便用 QSS 表达的自定义绘制（卡片、渐变、进度覆盖）则读取 `Theme::palette()` 的 `QColor`。两者共用同一套调色板，保证主题切换一致。

### 5.10 RAII 与 QFile / QDir

`QFile` 在析构时自动关闭，`mz_zip_archive` 则手动配对 `mz_zip_reader_end` + `fclose`（`ZipUtil` 中每个返回分支都确保释放，属于 C 资源的显式 RAII 管理）。`QDir().mkpath(...)` 幂等创建目录，`QDir::removeRecursively()` 用于重装前清理。

### 5.11 Win32 COM 与宽字符 API

`ShortcutManager::createShortcut` 是 COM 使用范式：`CoInitializeEx`（main 中一次）→ `CoCreateInstance` 取接口 → `QueryInterface` 取另一接口 → `Release`（注意每个接口都要释放，失败分支也要 `link->Release()`）。`DwmSetWindowAttribute`、`GetShortPathNameW`、`_wfopen` 都属于 Win32 宽字符 API，参数用 `utf16()` 传 `const wchar_t*`。

### 5.12 用到的 C++17 特性

`constexpr` 常量（`GameCardDelegate::kItemW`）、`inline` 函数（`Theme::pal` 等便捷访问器）、`enum class`（`Theme::Mode` 强类型枚举）、`std::function` 回调（进度/阶段回调、导入进度可返回 `false` 取消）、泛型 lambda、`QStringLiteral` 与原始字符串字面量 `R"CONF(...)CONF"`（内嵌 DOSBox 基线配置，免除转义）。

---

## 6. Doxygen API 文档生成

项目源码已按 Doxygen 风格注释（`/** ... */`、`@brief`、`@param`、`@return`、`@note`、`@see`），根目录 `Doxyfile` 已配置好中文输出：

- `OUTPUT_LANGUAGE = Chinese`、`CHARSSET = UTF-8`
- `GENERATE_HTML = YES`、`GENERATE_LATEX = NO`
- `INPUT = src`、`RECURSIVE = YES`
- `EXCLUDE = build build_qmake dist dist_qmake third_party`
- `OUTPUT_DIRECTORY = docs/doxygen`（已加入 `.gitignore`，产物不入库）

生成方式（本机 Doxygen 在 `D:\Dev\doxygen\doxygen.exe`，或任意在 PATH 中的 Doxygen）：

```bat
"D:\Dev\doxygen\doxygen.exe" Doxyfile
```

生成后打开 `docs/doxygen/html/index.html` 即可浏览按类/命名空间/文件组织的 API 文档。新增或修改函数时，请保持 `/** @brief ... @param ... @return ... */` 注释风格，Doxygen 会自动索引。

---

## 附录 A：源码索引

| 类 / 命名空间 | 文件 | 职责 |
|---|---|---|
| `Game` / `DisplayOptions` / `InstalledGame` | `src/Models.h` | 核心数据模型 |
| `AppPaths` | `src/AppPaths.{h,cpp}` | 路径计算、相对路径显示、8.3 短路径、目录创建 |
| `AppSettings` | `src/AppPaths.{h,cpp}` | `settings.ini` 读写与单例 |
| `MetadataStore` | `src/MetadataStore.{h,cpp}` | games.json/meta.json 校验、合并、检索、顺序保留 |
| `Urls` / `DownloadJob` | `src/Net.{h,cpp}` | 下载源编排、`.part` 原子下载与镜像回退 |
| `ZipUtil` | `src/ZipUtil.{h,cpp}` | miniz 封装：Unicode 路径、CRC 校验、安全解压 |
| `DownloadManager` | `src/DownloadManager.{h,cpp}` | 游戏下载/校验/解压/安装、本地 zip 导入与目录导入 |
| `InstallStore` | `src/InstallStore.{h,cpp}` | 安装索引、ASCII 目录名、清单记录、存档差量备份 |
| `ConfigGenerator` | `src/ConfigGenerator.{h,cpp}` | DOSBox-X 配置合成、显示选项覆盖、autoexec 改写 |
| `DosBoxManager` | `src/DosBoxManager.{h,cpp}` | DOSBox-X 下载/校验/解压、conf 准备与进程启动 |
| `CoverCache` | `src/CoverCache.{h,cpp}` | 封面两级缓存与懒加载队列 |
| `ShortcutManager` | `src/ShortcutManager.{h,cpp}` | COM 快捷方式与 PNG-ICO 生成 |
| `pinyinInitials` | `src/Pinyin.{h,cpp}` | GB2312 边界法拼音首字母 |
| `Theme` | `src/Theme.{h,cpp}` | 双主题调色板、QSS、DWM 标题栏、变更通知 |
| `runSelfTest` | `src/SelfTest.{h,cpp}` | 无头全链路自检 |
| `main` / `runLaunchMode` | `src/main.cpp` | 程序入口、运行模式分派 |
| `MainWindow` | `src/ui/MainWindow.{h,cpp}` | 主窗口、排序筛选检索、右键菜单 |
| `GameCardDelegate` | `src/ui/GameCardDelegate.{h,cpp}` | 游戏卡片自绘委托 |
| `DetailDialog` | `src/ui/DetailDialog.{h,cpp}` | 游戏详情、下载/卸载/快捷方式/本地 zip 导入/配置入口 |
| `SettingsDialog` | `src/ui/SettingsDialog.{h,cpp}` | 路径、显示参数、主题、DOSBox-X、元数据/导入设置 |
| `FirstRunDialog` / `MetadataFetcher` | `src/ui/FirstRunDialog.{h,cpp}` | 首次运行元数据下载/导入 |
| `DownloadDialog` | `src/ui/DownloadDialog.{h,cpp}` | 通用模态进度对话框 |
| `ConfEditDialog` | `src/ui/ConfEditDialog.{h,cpp}` | 自定义 conf 编辑 |
| `GameSettingsDialog` | `src/ui/GameSettingsDialog.{h,cpp}` | 单游戏显示选项覆盖 |
