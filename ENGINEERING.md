# DosGameLauncher 工程说明文档

> 面向维护者与二次开发者：说明项目架构、模块职责、关键算法、磁盘格式、构建方式与扩展方法。
> 用户向说明见 [README.md](README.md)，需求决策记录见 [docs/decisions.md](docs/decisions.md)。

## 1. 项目概览

DosGameLauncher 是一个 Windows 10 x64 绿色便携启动器，把 [rwv/chinese-dos-games](https://github.com/rwv/chinese-dos-games) 的 1898 款中文 DOS 游戏封装成「点图标即玩」的桌面体验：

- 展示全部游戏（封面卡片网格、状态/类型筛选、搜索含拼音首字母、排序）；
- 未安装游戏置灰，点击进入详情弹窗，可按需下载并自动校验、解压、安装；
- 首次启动游戏时若程序目录下没有 DOSBox-X，则自动下载固定版本并校验；
- 启动时自动把 jsdos 包内的 `.jsdos/dosbox.conf` 与用户显示偏好合成为每游戏独立的 DOSBox-X 配置，再以 `-noconsole -conf <conf>` 启动游戏；
- 游戏退出/卸载时自动把新增或改动的文件备份到 `saves/<游戏名>/`；
- 可在任意目录生成 `.lnk` 快捷方式，双击直达游戏且不显示启动器窗口。

### 1.1 技术栈

| 项 | 选型 |
|---|---|
| 语言 | C++17 |
| GUI 框架 | Qt 6.8.4（Widgets、Network、Concurrent；未使用 QML） |
| 压缩/校验 | miniz 3.0.2（内置源码，`third_party/miniz/`） |
| 平台 API | Win32：`DwmSetWindowAttribute`（暗色标题栏）、`IShellLinkW`/`IPersistFile`（快捷方式）、`GetShortPathNameW`（8.3 短路径）、`WideCharToMultiByte`（GBK 转码） |
| 编译器 | MinGW-w64 GCC 13.1.0 |
| 构建系统 | CMake ≥ 3.21 + Ninja（主）；qmake（等价备用） |
| 部署 | `windeployqt` 生成绿色目录，运行时零安装 |

### 1.2 运行形态

单进程桌面程序，无后台服务、无数据库、无注册表写入（除快捷方式由系统管理）。所有状态保存在程序目录下的 `data/`，缓存、游戏、存档、DOSBox-X 均在程序目录内（其中 `cache/`、`games/`、`shortcuts/` 可在设置中指向其他位置）。

## 2. 构建与运行环境

### 2.1 目录结构

```
<程序目录>/
├─ DosGameLauncher.exe       # 内嵌程序图标（IDI_ICON1，6 尺寸 PNG-ICO）
├─ Qt6Core.dll / Qt6Gui.dll / Qt6Widgets.dll / Qt6Network.dll / Qt6Concurrent.dll
├─ platforms/qwindows.dll, imageformats/qwebp.dll, tls/, styles/ ...   # windeployqt 部署
├─ cache/                    # 可配置，默认 <程序目录>/cache
│  ├─ games.json             # 仓库元数据（约 0.6 MB）
│  ├─ meta.json              # 简介 / 封面 / 下载地址（约 1.8 MB）
│  ├─ covers/                # 按需下载的封面（文件名即 cover key）
│  ├─ zips/                  # 保留下载的游戏压缩包（默认开启，文件名即下载时的文件名）
│  └─ tmp/                   # 下载临时文件（.part、游戏 zip、DOSBox-X zip）
├─ games/                    # 可配置，默认 <程序目录>/games
│  └─ g<md5 前 10 位>/       # 每个游戏一个 ASCII 目录
├─ dosbox/                   # DOSBox-X 便携版（缺失时自动下载）
├─ data/                     # 固定位于程序目录
│  ├─ settings.ini           # 设置
│  ├─ install.json           # 已安装记录
│  ├─ overrides.json         # 单游戏显示参数覆盖
│  ├─ confs/<ascii>.conf     # 每游戏生成的 DOSBox-X 配置
│  ├─ manifests/<ascii>.json # 安装时的文件清单（存档变化检测基准）
│  └─ icons/<ascii>.ico      # 由封面生成的快捷方式图标
└─ saves/<游戏名>/           # 存档备份（保留游戏内相对路径）
```

### 2.2 CMake 构建（`build.bat`）

`build.bat` 依次执行：工具探测 → CMake 配置 → Ninja 编译 → 复制 exe 到 `dist/DosGameLauncher/` → `windeployqt` 部署 Qt 运行库。工具路径按「**环境变量 → 常见安装路径探测 → 系统 PATH**」的优先级确定，无需写死本机路径：

| 变量 | 含义 | 探测的常见默认位置 |
|---|---|---|
| `QT_DIR`（或 `CMAKE_PREFIX_PATH`） | Qt 6.8 套件目录（其下应有 `bin\qmake.exe`、`bin\windeployqt.exe`） | `C:\Qt\6.8.*\mingw_64` |
| `MINGW_BIN` | 含 `g++.exe`、`gcc.exe` 的 MinGW 目录 | `C:\Qt\Tools\mingw1310_64\bin`、`C:\mingw64\bin`、`C:\msys64\mingw64\bin` |
| `CMAKE_BIN` | 含 `cmake.exe`、`ninja.exe` 的目录 | `C:\Program Files\CMake\bin`、`C:\Qt\Tools\CMake_64\bin` |

```bat
rem 工具不在默认位置时：
set QT_DIR=C:\Qt\6.8.4\mingw_64
set MINGW_BIN=C:\Qt\Tools\mingw1310_64\bin
set CMAKE_BIN=C:\Program Files\CMake\bin
build.bat
```

脚本会先检查 `windeployqt.exe`、`g++.exe` 与 Ninja 是否存在，缺失时给出明确报错并提示应设置的变量。等价的纯命令行：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$QT_DIR" \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ \
  -DCMAKE_MAKE_PROGRAM="$CMAKE_BIN/ninja.exe"
cmake --build build
windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw \
  --no-compiler-runtime dist/DosGameLauncher/DosGameLauncher.exe
```

`CMakeLists.txt` 要点：

- `qt_add_executable(DosGameLauncher WIN32 ...)`：无控制台窗口；
- Qt 路径通过 `CMAKE_PREFIX_PATH`（cmake `-D` 或环境变量）或 `QT_DIR` 环境变量定位，不写死本机路径；`windres` 的探测提示包含 `MINGW_BIN`；
- `CMAKE_AUTOMOC ON`（所有带 `Q_OBJECT` 的头文件均在 `APP_SOURCES` 中列出，moc 才能发现）；
- 编译宏：`UNICODE _UNICODE MINIZ_NO_TIME WIN32_LEAN_AND_MEAN NOMINMAX`；
- 链接：`Qt6::Widgets Qt6::Network Qt6::Concurrent` 以及 `shell32 ole32 uuid advapi32 dwmapi`；
- include 路径：`src`、`third_party/miniz`。

### 2.3 qmake 构建（`qmake_build.bat`）

`DosGameLauncher.pro` 与 `CMakeLists.txt` 源码/头文件/宏/链接库一一对应，`CONFIG += c++17 release warn_on windows`、`CONFIG -= console debug`，产物在 `build_qmake/`，部署到 `dist_qmake/`。同样支持 `QT_DIR`、`MINGW_BIN` 环境变量覆盖。也可直接用 Qt Creator 打开 `.pro` 文件。

> 注意：工具探测优先级为环境变量 → 常见安装路径 → PATH；若本机装有多个 Qt 版本，建议显式设置 `QT_DIR` 以免选错。

### 2.4 发布打包（7-Zip，7z 格式）

发布目录为 `dist/DosGameLauncher/`（或 qmake 的 `dist_qmake/`）。打包前删除 `data/`、`cache/`、`games/`、`dosbox/`、`saves/`、`selftest.log` 等运行时产物。发布包统一为 **7z 格式**，用 7-Zip 生成（将 `7z.exe` 加入 PATH，或使用其完整路径）：

```bat
rem 绿色便携包：在 dist 目录下执行，归档内顶层目录为 DosGameLauncher\
cd dist
7z a -t7z -mx=9 ..\release\DosGameLauncher-win64-portable.7z DosGameLauncher
```

校验：`7z t <archive.7z>` 应输出 `Everything is Ok`。

自动发版由 GitHub Actions 完成（见 `.github/workflows/build.yml`）：push main / PR / 手动触发时编译并上传 workflow Artifact；打 `v*` tag 时创建 Release 并上传 `DosGameLauncher-win64-portable-<tag>.7z`。源码本身即通过仓库分发，不再单独打包源码 7z。

## 3. 架构总览

```
┌──────────────────────────────────────────────────────────────────────────┐
│                              表现层 src/ui                                │
│  MainWindow  DetailDialog  SettingsDialog  FirstRunDialog                │
│  GameSettingsDialog  ConfEditDialog  DownloadDialog  GameCardDelegate    │
└───────────────┬───────────────────────────────┬──────────────────────────┘
                │ 调用 / 信号槽                  │ 绘制
┌───────────────▼───────────────────────────────▼──────────────────────────┐
│                            应用服务层 src/                                 │
│  DownloadManager   DosBoxManager   ShortcutManager   CoverCache          │
│  MetadataStore     InstallStore    ConfigGenerator   MetadataFetcher*    │
└───────┬───────────────────┬───────────────────┬──────────────────────────┘
        │                   │                   │
┌───────▼───────┐   ┌───────▼───────┐   ┌───────▼────────┐   ┌─────────────┐
│ 基础设施 src/  │   │ 平台封装      │   │ 第三方          │   │ 主题        │
│ AppPaths      │   │ Theme(DWM)    │   │ miniz 3.0.2     │   │ Theme.h QSS │
│ AppSettings   │   │ Shortcut(COM) │   │                 │   │             │
│ Net/ZipUtil   │   │ Pinyin(GBK)   │   │                 │   │             │
│ Models.h      │   │               │   │                 │   │             │
└───────────────┘   └───────────────┘   └─────────────────┘   └─────────────┘
```

\* `MetadataFetcher` 声明在 `ui/FirstRunDialog.h`，实现位于 `ui/FirstRunDialog.cpp`，负责元数据的同步下载/校验/导入。

设计原则：

- **单例服务**：`MetadataStore`、`InstallStore`、`DownloadManager`、`DosBoxManager`、`CoverCache`、`AppSettings` 均为 `instance()` 单例，在 GUI 主线程使用（`extractAndPrepare` 显式设计为线程安全，在 `QtConcurrent` 工作线程执行）。
- **信号驱动**：下载进度/完成、安装记录变化、封面就绪、元数据重载均通过 Qt 信号广播，UI 不轮询。
- **无隐式网络**：启动时只读本地缓存；元数据下载由首次引导或设置页显式触发；封面与游戏包按需下载。
- **路径集中管理**：所有路径拼接只出现在 `AppPaths` / `InstallStore` / `ConfigGenerator`，UI 不手拼路径。

## 4. 数据模型（`src/Models.h`）

| 结构 | 字段 | 说明 |
|---|---|---|
| `Game` | `identifier` | 游戏标识（中文名，如 `仙剑奇侠传`），同时是缓存/安装/覆盖的键 |
| | `nameZh` / `nameHant` / `nameEn` | 简中 / 繁中 / 英文名 |
| | `executable` | 来自 `games.json` 的启动文件名 |
| | `type` | 类型码：ACT/SIM/RPG/AVG/PUZ/SLG/HGA/SPG/RTS |
| | `year`、`filesize` | 发行年份、包大小（字节） |
| | `coverFilename` | 仓库 `img/` 下的封面文件名 |
| | `coverImage` | `meta.json` 的 `image` 字段（`<hash>.webp`） |
| | `binaryJsDos` | `meta.json` 的 `binary_jsdos` 字段（`<hash>.zip`） |
| | `img`、`cdrom`、`floppy` | 光盘/软盘镜像信息（用于默认 autoexec） |
| | `description`、`keymaps`、`cheats` | 简介（zh-Hans）、按键说明（已拼成一行）、秘籍列表 |
| | `order`、`pinyin` | 仓库原顺序索引、名称拼音首字母（加载时计算） |
| `DisplayOptions` | `fullscreen`、`aspect`、`autolock`、`sound` | 默认 `false/true/true/true` |
| | `cycles`、`memsize`、`windowResolution` | 默认 `"auto"`、`0`（跟随游戏）、`"1024x768"` |
| `InstalledGame` | `identifier`、`dirName`、`rootRel` | 标识、ASCII 目录名、DOSBox 挂载根相对 `dirName` 的子目录（`.` 表示根） |
| | `executable`、`sizeBytes`、`installedAt`、`customConf` | 实际启动文件名、安装体积、时间戳、是否使用手改配置 |

辅助函数：`Game::displayName()`（优先 `nameZh`）、`Game::sizeText()`（KB/MB/GB）、`Game::typeLabel()`（类型码到中文标签，未知码原样返回）。

## 5. 路径与设置（`AppPaths.{h,cpp}`）

### 5.1 路径表

| 函数 | 值 | 可配置 |
|---|---|---|
| `appDir()` | `QCoreApplication::applicationDirPath()`（缓存于静态变量） | 否 |
| `dataDir()` | `<app>/data` | 否 |
| `settingsFile()` | `<app>/data/settings.ini` | 否 |
| `cacheDir()` | `settings[paths/cache]`，空则 `<app>/cache` | 是 |
| `coversDir()` / `tmpDir()` | `<cache>/covers` / `<cache>/tmp` | 随 cache |
| `zipsDir()` | `<cache>/zips`（保留下载的游戏 zip） | 随 cache |
| `gamesDir()` | `settings[paths/games]`，空则 `<app>/games` | 是 |
| `savesDir()` | `<app>/saves` | 否 |
| `dosboxDir()` | `<app>/dosbox` | 否 |
| `dosboxExe()` | `settings[paths/dosbox]`，空则 `<app>/dosbox/dosbox-x.exe` | 是 |
| `confDir()` / `iconDir()` / `manifestDir()` | `<app>/data/confs` / `icons` / `manifests` | 否 |
| `installFile()` / `overridesFile()` | `<app>/data/install.json` / `overrides.json` | 否 |
| `shortcutsDir()` | `settings[paths/shortcuts]`，空则系统桌面（`QStandardPaths::DesktopLocation`） | 是 |

`ensureCoreDirs()` 创建 `data`、`cache`、`covers`、`tmp`、`zips`、`games`、`saves`、`confs`、`icons`、`manifests`（不创建 `dosbox`，由下载流程按需创建）。

### 5.2 路径显示与输入解析

- `displayPath(absPath)`：`cleanPath` 后与程序目录比较（大小写不敏感）。等于程序目录返回 `"."`；位于程序目录内返回去掉前缀的相对路径（原生反斜杠，如 `cache`、`games`、`dosbox\dosbox-x.exe`）；位于外部返回完整原生路径（如 `C:\Users\<用户名>\Desktop`）。状态栏、设置页、首次引导、卸载/快捷方式提示、配置编辑提示统一调用。
- `resolveInputPath(text)`：去空白；空串返回空串；绝对路径返回 `cleanPath`；相对路径解释为 `<app>/<text>`。设置页保存、浏览对话框起点、快捷方式目录解析均使用它。
- `shortPath(path)`：路径全 ASCII 时原样返回；否则调用 `GetShortPathNameW` 获取 8.3 短路径，若结果仍含非 ASCII 或调用失败则回退原路径。用于把含中文的配置路径传给 DOSBox-X（`-conf`）。

### 5.3 `AppSettings`（`data/settings.ini`）

每次读写即时打开 `QSettings(IniFormat)`，`sync()` 落盘。键：

```ini
[paths]
cache=            ; 空 = <app>/cache；非空为绝对路径
games=            ; 空 = <app>/games
shortcuts=        ; 空 = 桌面
dosbox=           ; 空 = <app>/dosbox/dosbox-x.exe

[display]
fullscreen=false
aspect=true
autolock=true
sound=true
cycles=auto
memsize=0
windowResolution=1024x768

[download]
keepZips=true     ; 保留下载的游戏压缩包到 <cache>/zips（默认 true）

[pins]
games=仙剑奇侠传   ; 置顶游戏 identifier 列表；为空时移除该键，避免写出 @Invalid()

[ui]
theme=light        ; 界面主题 dark（默认，留空）或 light
```

`SettingsDialog::save()` 会把与默认值相同的路径写回空串，保持 ini 干净且默认值随程序目录移动。`AppSettings::pinnedGames()` / `isPinned()` / `setPinned()` / `setPinnedGames()` 管理置顶列表，`setPinnedGames` 在列表为空时调用 `st.remove("pins/games")` 清空该键。

## 6. 元数据层

### 6.1 数据来源与字段映射（`MetadataStore`）

`cache/games.json`（仓库元数据）结构：

```json
{
  "games": {
    "仙剑奇侠传": {
      "identifier": "仙剑奇侠传",
      "name": { "zh-Hans": "仙剑奇侠传", "zh-Hant": "仙劍奇俠傳", "en": "The Legend of Sword and Fairy" },
      "executable": "PAL.EXE",
      "type": "RPG",
      "releaseYear": 1995,
      "filesize": 12345678,
      "coverFilename": "cover.png",
      "img": "",
      "cdrom": "",
      "floppy": "no",
      "keymaps": { "方向键": "移动", "空格": "确认" },
      "cheats": { "无限金钱": "..." }
    }
  }
}
```

`cache/meta.json`（api.dos.lol）结构：

```json
{
  "games": [
    {
      "identifier": "仙剑奇侠传",
      "image": "<hash>.webp",
      "binary_jsdos": "<hash>.zip",
      "description": { "zh-Hans": "……" }
    }
  ]
}
```

合并规则（`MetadataStore::loadFromCache`）：

1. 必须有 `games.json`，否则失败并返回错误；`meta.json` 可选，缺失或校验失败时 `m_hasMeta=false`（此时无简介/封面 hash/下载地址，仅能浏览与导入本地 zip）。
2. **保持仓库顺序**：`QJsonObject` 的 `QMap` 语义会丢失原文顺序，因此直接扫描 `games.json` 原始字节中的 `"identifier"` 键并按出现顺序解析出 id 列表；扫描未覆盖的条目追加到末尾。
3. 以 `games.json` 为主表构建 `Game`，从 `meta.json` 按 identifier 填入 `coverImage`、`binaryJsDos`、`description`。
4. `keymaps` 拼成 `键：值` 用三个空格连接；`cheats` 拼成 `键 → 值`；`pinyin = pinyinInitials(nameZh)`；建立 `identifier → index` 哈希。
5. 完成后发出 `reloaded()`（`CoverCache` 借此清空排队用的游戏映射）。

`games.json` 中「同级生2」在 `api.dos.lol` 无条目，因此 `binaryJsDos` 为空，在线下载会提示改用本地导入，其余字段正常展示。

### 6.2 校验规则

| 函数 | 规则 |
|---|---|
| `validateGamesJson` | 合法 JSON 对象；`games` 为对象且条目数 ≥ 1000；至少 90% 条目同时含非空 `identifier` 与 `executable` |
| `validateMetaJson` | 合法 JSON 对象；`games` 为数组且条目数 ≥ 1000；至少 90% 条目同时含非空 `identifier` 与 `binary_jsdos` |

### 6.3 拼音首字母（`Pinyin.{h,cpp}`）

- `WideCharToMultiByte(936, ...)` 把 UTF-16 转为 GBK 字节流；
- 单字节 ASCII 字母数字保留并转小写，其余单字节跳过；
- 双字节按 `(hi<<8)|lo` 得到 GB2312 区位码，落在 `0xB0A1..0xD7F9`（一级汉字，按拼音排序）时，在 23 个边界码表 `kBounds` 中查找所属区间，映射到 `"abcdefghjklmnopqrstwxyz"`（无 i/u/v）；
- 二级汉字、符号不产生首字母；多音字按 GB2312 排序取默认读音（如「传」→ `c`，故「仙剑奇侠传」→ `xjqxc`）。

### 6.4 网络层（`Net.{h,cpp}`）

**`DownloadJob`**：单文件下载任务，支持多 URL 顺序回退。

- 状态：`start(urls, destFile)` → 依次尝试每个 URL；写入 `destFile + ".part"`，HTTP 2xx 且文件非空才 `rename` 为正式文件（先删旧文件），保证半成品不会以正式名出现；
- 请求：`User-Agent: DosGameLauncher/1.0 (Qt)`、`Accept: */*`、重定向策略 `NoLessSafeRedirectPolicy`、`setTransferTimeout(60000)`；
- 进度：`progress(received, total)`，`total` 未知时为 -1；
- 任一 URL 失败（网络错误、非 2xx、空文件、写盘失败）自动尝试下一个；全部失败发出 `finished(false, lastError)`；`abort()` 立即中止并删除 `.part`；
- 析构时清理临时文件与回复对象。

**`Urls` 表**（`kGhProxy = "https://gh-proxy.org/"`，GitHub 资源先走加速前缀、失败回退直连）：

| 函数 | URL 顺序 |
|---|---|
| `gamesJson()` | `https://gh-proxy.org/https://raw.githubusercontent.com/rwv/chinese-dos-games/master/games.json` → 直连 |
| `metaJson()` | `https://api.dos.lol/v1/games` → `https://api-workers.dos.lol/v1/games` |
| `cover(image)` | `https://images.dos.lol/<image>` → `https://0.images.dos.lol/<image>` |
| `coverFromRepo(id, file)` | `gh-proxy` 前缀的 `raw.githubusercontent.com/rwv/chinese-dos-games/master/img/<urlencoded id>/<file>` → 直连 |
| `gameZip(binaryJsDos)` | `https://binary.dos.lol/<zip>` → `https://0.binary.dos.lol/<zip>` → `https://1.binary.dos.lol/<zip>` |
| `dosboxX()` | `gh-proxy` 前缀的 `github.com/joncampbell123/dosbox-x/releases/download/dosbox-x-v2026.12.01/dosbox-x-mingw64-2026.12.01-portable.zip` → 直连 |
| `dosboxXSha256()` | `a4d49ae9807bd09e0672a1687c4291486f778a8f2330d25486e921dbbd79d87f` |
| `dosboxXSize()` | `46646768` 字节 |

## 7. 下载、校验与安装

### 7.1 校验矩阵

| 对象 | 校验手段 |
|---|---|
| `games.json` | JSON 解析 + `validateGamesJson` 结构校验 |
| `meta.json` | JSON 解析 + `validateMetaJson` 结构校验 |
| 封面 | 下载后 `QImageReader`（`setDecideFormatFromContent(true)`）实际解码成功；失败则删除并标记该 key 失败 |
| 游戏 zip（在线/本地） | miniz 全包校验 `mz_zip_validate_file_archive`（结构 + 每条目 CRC32）→ 解压（逐条 CRC）→ 确认可执行文件存在 |
| DOSBox-X zip | 文件大小 + SHA-256 + `ZipUtil::verifyArchive` + 解压后 `dosbox-x.exe` 存在且 > 1 MB |

### 7.2 `ZipUtil`（miniz 封装）

- **Unicode 路径安全**：miniz 自带的 `mz_zip_reader_init_file` / `mz_zip_validate_file_archive` / `mz_zip_reader_extract_to_file` 内部使用窄字符 `fopen`，在中文 Windows 上遇到非 ASCII 路径（中文 zip 文件名、含中文的程序目录或输出目录）会以 `MZ_ZIP_FILE_OPEN_FAILED` 失败。因此统一改为：`_wfopen(UTF-16 路径, L"rb")` 打开文件 → `mz_zip_reader_init_cfile` 把 `FILE*` 交给 miniz（CFILE 类型由调用方负责 `fclose`）→ `mz_zip_validate_archive` 校验已打开的归档；解压用 `mz_zip_reader_extract_to_callback` 流式写入 `QFile`（Unicode 安全的输出路径），miniz 在流式解压时仍逐条校验 CRC32；
- `verifyArchive(zipPath, err, entryCount)`：按上述方式打开后 `mz_zip_validate_archive` 全量 CRC 校验，返回条目数；
- `extractAll(zipPath, destDir, err)`：逐条读取，`safeRelativePath` 拒绝绝对路径、盘符、`..` 与空段（防路径穿越），目录条目建目录，文件条目经回调写入 `QFile`（解压时再次校验 CRC），失败删除半成品文件，返回解压文件数，失败返回 -1；
- `extractSubdir(zipPath, prefix, destDir, err)`：只解压指定前缀下的条目并剥离前缀，0 个条目视为失败；
- `listEntries(zipPath)`：调试用条目列表；
- 错误文本把 miniz 错误码映射为中文提示：`无法打开压缩包`、`CRC 校验失败，文件可能损坏`、`压缩包结构损坏`、`不是有效的 zip 压缩包`（中央目录缺失/非 zip）、`不支持的压缩方法（仅支持 Deflate / Store…）`（代码 4）、`压缩包已加密，无法读取`（代码 5）等。

### 7.3 `DownloadManager`（单例）

**在线安装 `startGame(const Game &g)`**：

1. 若 `m_tasks` 已有该游戏则忽略（防重复点击）；若 `binaryJsDos` 为空直接发 `gameFinished(id, false, "该游戏缺少下载信息…")`；
2. 创建 `Task` 并 `gameStarted(id)`；目标临时文件 `<cache>/tmp/<binaryJsDos>`；
3. `DownloadJob` 下载，`progress` 转发为 `gameProgress(id, recv, total)`；
4. 下载成功后进入阶段「正在校验并解压…」，`QtConcurrent::run(extractAndPrepare)` 在工作线程执行，主线程用 `QFutureWatcher` 接收；
5. 成功 → `commitInstall`（`markInstalled` 写 `install.json` 并广播 `changed()`，`recordManifest` 写清单）→ `finishTempZip(tmpZip)`：若 `AppSettings::keepGameZips()` 为 true（默认），把临时 zip 移动（跨卷时复制后删除）到 `<cache>/zips/<下载时的文件名>`，同名覆盖；否则删除临时 zip → `gameFinished(id, true)`；
6. 失败（校验/解压失败）→ 删除临时 zip（损坏包不保留）→ `gameFinished(id, false, error)`。

**`installLocalZip(g, zipPath, err)`**：同步执行 `extractAndPrepare` + `commitInstall`（UI 以等待光标包裹），与在线安装走同一套校验与安装逻辑；本地 zip 只读取，不复制到 `zips/`，也不删除源文件。

**`importZipDirectory(dir, onProgress)`（zip 目录批量导入）**：

- 列出 `dir` 下所有 `*.zip`（按文件名排序）；基于当前元数据建立两张映射：`binaryJsDos`（小写）→ 游戏、`<identifier>.zip`（小写）→ 游戏；
- 逐个文件：先调用 `onProgress(fileName, index1Based, total)`，返回 `false` 即取消并停止后续文件；文件名不匹配任何游戏记入 `unmatched`；同一游戏在本轮已处理过记入 `duplicates`（跳过）；否则调用 `installLocalZip`，成功记入 `imported`（identifier 列表），失败记入 `failed`（`"文件名：原因"`）；
- 返回 `ImportZipResult{imported, unmatched, duplicates, failed, cancelled}`；每成功安装一个游戏都会经 `InstallStore::changed()` 通知主窗口刷新计数与卡片状态。

`cancelGame(id)`：移除任务、断开信号、`abort()` 下载并发出 `gameFinished(id, false, "已取消下载")`。

**`extractAndPrepare(g, zipPath)`**（静态、线程安全，不触碰 UI/单例可变状态）：

1. `verifyArchive` 全包 CRC；失败返回错误；
2. 目标目录 `<gamesDir>/g<md5 前 10 位>`，若已存在先 `removeRecursively`（重装/覆盖安装）；
3. `extractAll` 解压；失败清理目标目录；
4. `findExecutable(dest, g.executable)` 定位启动文件；
5. 递归统计文件总大小；
6. 返回 `ExtractResult{ok, dirName, rootRel, executable, size}`。

**`findExecutable(root, exeName, rootRelOut)` 查找顺序**：

1. 根目录精确名 → 根目录加 `.EXE/.COM/.BAT`（不区分大小写）；
2. 递归子目录同样规则，命中时 `rootRel` 记录子目录相对路径；
3. 回退：根目录任意 `*.exe/*.bat/*.com`，优先基名为 `PLAY/START/RUNME/GAME/MAIN` 的文件；
4. 最后递归查找任意可执行文件（跳过 `.jsdos/`）。

### 7.4 `InstallStore`（单例）

- `asciiDirName(identifier)`：`"g" + md5(utf8 identifier)` 十六进制前 10 位，保证游戏目录纯 ASCII，规避 DOSBox 对中文路径的兼容问题；
- `sanitizeName(name)`：把 `<>:"/\|?*` 与控制字符替换为 `_`，去掉末尾 `.`/空格，空则 `"game"`，用于 `saves/<游戏名>` 与 `.lnk` 文件名；
- `load()`：读取 `data/install.json`，跳过目录已不存在的条目（磁盘被手动删除后自动清理显示状态）；
- `save()`：写回 `install.json`（缩进 JSON，键为 identifier）；
- `gameDir(id)` = `<gamesDir>/<dirName>`；`gameRoot(id)` = `gameDir` 或 `gameDir/<rootRel>`（DOSBox 挂载 C: 的目录）；
- `markInstalled` / `removeInstalled` / `setCustomConf` 均落盘并发出 `changed()`；
- `recordManifest(id)`：递归遍历 `gameRoot` 下所有文件（跳过 `.jsdos/`），记录 `相对路径 → [size, mtime 毫秒]` 到 `data/manifests/<ascii>.json`；
- `backupSaves(id)`：再次遍历，凡不在清单中或 size/mtime 发生变化的文件复制到 `saves/<sanitizeName(identifier)>/<相对路径>`（覆盖旧文件），返回复制数量；清单不更新，因此同一改动在下次退出时会再次覆盖备份（幂等）；
- 卸载流程（在 `DetailDialog::doUninstall`）：确认框显示存档路径 → `backupSaves` → 递归删除游戏目录 → 删除该游戏 conf → `removeInstalled`（同时删清单）。`saves/` 与图标保留。

### 7.5 `install.json` / 清单格式

```json
{
  "吃豆人初代": {
    "dirName": "g3f2a1b0c9d",
    "rootRel": ".",
    "executable": "PACMAN.EXE",
    "sizeBytes": 123456,
    "installedAt": 1766486400000,
    "customConf": false
  }
}
```

```json
{
  "PACMAN.EXE": [123456, 1766486400123],
  "SAVE.DAT": [512, 1766486500456]
}
```

## 8. DOSBox-X 管理（`DosBoxManager`）

- `isInstalled()`：`exePath()` 存在、为文件且 > 1 MB；
- `verifyAndExtract(zipPath, err)`（静态）：大小等于 `dosboxXSize()` → 流式计算 SHA-256 比对 → `ZipUtil::verifyArchive` → 解压到 `<app>/dosbox`，优先前缀 `mingw-build/mingw-sdl2/`，失败回退 `mingw-build/mingw/` → 检查 `dosbox-x.exe`；
- `downloadAndInstall(err, onProgress, onStage)`：无界面版本（自检与对话框内部使用）。若 `<cache>/tmp/dosbox-x-portable.zip` 已存在且校验解压通过则直接复用（中断后重试免重下）；否则 `DownloadJob` 下载（嵌套事件循环）→ `QtConcurrent` 执行 `verifyAndExtract` → 删除 zip → `installed()`；
- `ensureInstalled(parent)`：弹出 `DownloadDialog`（隐藏取消按钮），`QTimer::singleShot(80, ...)` 在对话框显示后开始下载，结束后 `allowClose(true)` 再 `accept()` 或显示错误；失败原因通过 `property("lastError")` 返回；
- `launch(identifier, err)`：
  1. 元数据中查找游戏、检查已安装；
  2. 若未标记 `customConf` 或 conf 文件丢失 → `ConfigGenerator::writeConf`（若标记了 custom 但文件被删，重置 `customConf=false`）；
  3. `startDosbox(confPath)`：`QProcess` 启动 `<dosboxExe>`，工作目录为 dosbox 所在目录，参数 `-noconsole -conf <shortPath(conf)>`，`waitForStarted(8000)`；返回 `QProcess*` 由调用方持有并监听 `finished`。
- 进程退出后的存档备份由调用方（`MainWindow::launchGame` 或 `--launch` 模式）负责。

## 9. 配置生成（`ConfigGenerator`）

### 9.1 输入与优先级

`buildConf(g, ig)` 的合成顺序（后者覆盖前者）：

1. **内置基线 `kBaseConf`**：`[sdl] [dosbox] [cpu] [mixer] [render] [midi] [sblaster] [gus] [speaker] [joystick] [serial] [dos] [ipx]` 的 DOSBox-X 默认值（`machine=svga_s3`、`memsize=16`、`cycles=auto`、`sb16`、`nosound=false` 等）；
2. **jsdos 包内配置**：`bundleConfPath` 依次查找 `gameRoot/.jsdos/dosbox.conf`、`/.jsdos/DOSBOX.CONF`、`/.JSDOS/dosbox.conf`；解析后把除 `[sdl]`、`[autoexec]` 外的所有段/键合并进基线（`[sdl]` 由启动器统一控制；`[autoexec]` 单独处理）；
3. **显示参数**（`optionsFor(identifier)` = 全局 `AppSettings::globalDisplay()` 叠加 `data/overrides.json` 中该游戏的键）：
   - `[sdl]`：`fullscreen`、`autolock`、`output=default`、`waitonerror=false`、`windowresolution`
   - `[render]`：`aspect`、`scaler=none`
   - `[mixer]`：`nosound = !sound`
   - `[cpu]`：`cycles`（非空时）
   - `[dosbox]`：`memsize`（> 0 时）、`captures=<gameRoot>/captures`
4. **`[autoexec]`**：包内存在非空 autoexec 时用 `rewriteAutoexec` 改写；否则用 `defaultAutoexec` 生成；若改写后的 autoexec 没有 `exit` 行则追加 `exit`，确保启动命令返回后 DOSBox-X 自动关闭。

### 9.2 配置解析器

`parseConf(text)` 为轻量 INI 解析器：段名与键名转小写；跳过空行与 `#`/`;` 注释；`[autoexec]` 内按原始行保留（不解析键值）；同名键后值覆盖前值；保持段与键的插入顺序（`sectionOrder` + 有序键值对），输出时按原顺序重写，未知段原样保留。

### 9.3 autoexec 改写规则（`rewriteAutoexec`）

- 按行分词，支持双引号包裹的含空格路径（`tokenizeLine`）；空行原样保留；
- `mount <drive> <path>`：`<path>` 为 `.`、`./...`、`.\...` 或任何非绝对路径时，解析为相对 `gameRoot` 的绝对路径并加引号；
- `imgmount <drive> <image> -t <type>`：跳过 `-` 开头参数、`-t` 后紧跟的类型名以及 `iso/cdrom/floppy/fat/hdd` 等类型词，其余非引号路径 token 解析为相对 `gameRoot` 的绝对路径并加引号；
- 其他命令：仅把以 `./` 或 `.\` 开头的 token 改写为绝对路径；
- 路径解析 `resolveRelativeToken` 去掉前导 `./`；`resolveCaseInsensitive` 逐级在磁盘上做大小写不敏感匹配（DOS 包内常见大小写与 JSON 不一致），找不到则保留原名；
- 引号路径使用原生反斜杠：`"C:\...\games\gxxxx\cd.iso"`。

### 9.4 默认 autoexec（无 bundle 配置时）

`defaultAutoexec(g, ig)` 依次输出：

```
mount c "<gameRoot>"
c:
imgmount d "<root>/<img 或自动发现的 iso/cue>" -t iso     ; 仅当存在镜像
imgmount a|b "<root>/<img/ima>" -t floppy                  ; 仅当 g.floppy 为 a/b 且存在镜像
<ig.executable 或 g.executable>
exit
```

镜像定位：优先 `g.img`（`resolveCaseInsensitive` 校验存在），否则在根目录查找 `*.iso/*.cue`（含大写扩展名过滤）；软盘同理查找 `*.img/*.ima`。

### 9.5 输出与自定义

- 输出路径 `data/confs/<ascii>.conf`，头部写入两行注释（游戏标识、bundle 配置来源路径）；
- `writeConf(g, ig, err)`：生成并写文件；
- `data/overrides.json`：`saveOverride` 写入该游戏全部 7 个显示字段；`clearOverride` 删除条目；`hasOverride` 查询；
- 手动编辑（`ConfEditDialog`）保存后 `install.json` 中 `customConf=true`，之后 `DosBoxManager::launch` 不再覆盖 conf；「恢复默认生成」或「游戏设置 → 保存」会把 `customConf` 复位为 `false` 并立即重新生成。

## 10. 封面缓存（`CoverCache`）

- **key 规则**：有 `coverImage` 用 `coverImage`（如 `<hash>.webp`）；否则若有 `coverFilename`，用 `repo_<md5(identifier) 前 16 位>_<coverFilename>`；都没有则返回空（只显示占位图，不发请求）；
- 磁盘位置 `<cache>/covers/<key>`，文件名本身带扩展名，可直接作为图片读取；
- 内存缓存：缩放后的 `QPixmap` 以 `key:WxH` 缓存；`QImage` 以 key 缓存；
- `coverPixmap(g, size)`：命中内存 → 读磁盘（解码失败删除损坏文件并重新请求）→ 否则入队请求并立即返回**占位图**（基于名称 hash 的渐变色块 + 首字）；图片按 `KeepAspectRatioByExpanding` 缩放后居中裁剪填充；
- `coverImage(g)`：详情弹窗与图标生成用的原图；未缓存时触发请求并返回空图；
- **队列与并发**：最多 4 个并发 `DownloadJob`；`m_queued` / `m_inflight` 去重，避免同一 key 重复入队导致队列卡住；失败 key 记入 `m_failed`，本次会话不再重试（`clearFailures()` 可清除）；
- URL 顺序：`Urls::cover(coverImage)`（images.dos.lol 及备用域）→ `Urls::coverFromRepo(identifier, coverFilename)`（仓库 `img/` 经加速）；没有 `meta.json` 且无 `coverFilename` 时不请求；
- 下载完成用 `QImageReader` 校验可解码，成功发 `coverReady(key)`（主窗口重绘视口，详情弹窗刷新封面），失败删除文件并标记失败。

## 11. 快捷方式与图标（`ShortcutManager`）

- `lnkFileName(g)` = `sanitizeName(displayName()) + ".lnk"`；
- `createShortcut(g, targetDir, err, lnkPathOut)`：
  - `CoCreateInstance(CLSID_ShellLink)` 创建 `IShellLinkW`；
  - `SetPath` = 当前启动器 exe 路径；`SetArguments` = `--launch "<identifier>"`；`SetWorkingDirectory` = 程序目录；`SetDescription` = `启动中文 DOS 游戏：<名称>`；`SetIconLocation` = 生成的 `.ico`（索引 0）；
  - 通过 `IPersistFile::Save(lnkPath, TRUE)` 写盘；
  - 目标目录不存在时自动 `mkpath`；
- `ensureIcon(g)`：图标缓存 `data/icons/<ascii>.ico` 已存在且 > 100 字节则复用；否则取 `CoverCache::coverImage(g)`（无封面用名称 hash 渐变的占位图标），居中裁成正方形，缩放为 `256/64/48/32/16` 五个尺寸；`writeIco` 手写 ICO 容器：ICONDIR(0,1,count) + 每条目 16 字节目录项（宽高字节 256 记为 0，planes=1，bpp=32，长度与偏移）+ 各尺寸 PNG（ARGB32）数据；Vista 及以上系统原生支持 PNG 条目；
- 批量创建：设置页「为全部已安装游戏创建快捷方式」遍历 `InstallStore::installedList()` 逐个调用并汇总成功/失败。

### 11.1 程序图标（`assets/`）

程序自身图标为「经典蓝窗」：蓝色圆角 DOS 窗口（`#2f6fe4`）+ 红/黄/绿窗口圆点 + 深蓝黑内容区（`#111827`）+ 亮绿 `C:\>` 提示符（`#4ade80`）+ 琥珀光标 + 紫色游戏手柄带彩色按钮。固定配色，不随 dark/light 主题变化。

- `assets/app_icon.svg`：矢量源图（112×112 viewBox）；
- `assets/app.ico`：从 SVG 渲染出的多尺寸 PNG-ICO（16/32/48/64/128/256，ARGB32，Vista+ 原生支持）；
- `tools/gen_icon.cpp`：基于 `Qt6Svg` + `QPainter` 渲染各尺寸并按 `ShortcutManager::writeIco` 相同格式打包的离线生成工具（不参与主程序构建，编译命令见源码内注释）；
- `assets/app.qrc`：把 `app.ico` 编入 Qt 资源 `:/app.ico`，`main.cpp` 启动即 `app.setWindowIcon(QIcon(":/app.ico"))`，用于窗口标题栏与任务栏；
- `assets/app.rc`：`IDI_ICON1 ICON "assets/app.ico"`，qmake 经 `RC_FILE` 编入 exe，CMake 则由 `file(WRITE ...)` 生成带绝对路径的 `.rc` 后用 `windres` 自定义命令编译（避开 CMake 内置 `.rc` 规则对含空格路径 `-I` 参数的截断）。两者都让 exe 文件在资源管理器/任务栏显示图标。

## 12. 双主题与标题栏（`Theme.{h,cpp}`）

- **模式**：`Theme::Mode { Dark, Light }`，`name()`（`dark`/`light`）、`fromName()`（未知值回退 Dark）、`currentMode()` / `setCurrentMode()`（仅改状态并发 `Theme::Notifier::changed` 信号）、`applyToApplication(app, mode)`（应用 QSS + 刷新标题栏 + 发通知）。默认 `dark`，由 `AppSettings::theme()` 读取 `settings.ini [ui] theme`（默认 `dark` 时 `setTheme` 移除该键，保持 ini 干净）。
- **配色**：`palette(Mode)` 返回 `Theme::Palette` 结构体（bg/panel/sidebar/card/cardHover/cardUninstalled/cardUninstalledHover/border/borderHover/text/title/muted/dim/accent/success/warning，以及卡片自绘用的 coverDim/coverGradient/chip*/pinBadge*/typeChip*/downloadOverlay/progressTrack/downloadText/titleUninstalled）；`dark` 沿用原暗色（bg `#14171d`、card `#1e2430`、accent `#4c8dff`），`light` 为 Qt Creator Light 2024 风格浅色（bg `#f8f9fa`、card `#ffffff`、sidebar `#f3f4f6`、text `#1f2328`、强调色仍 `#4c8dff`）。
- `styleSheet(Mode)`：以同一份 QSS 模板 + `@TOKEN@` 占位符按调色板替换生成两套样式；通过 `objectName` 选择器区分主按钮 `primaryButton`、危险按钮 `dangerButton`、幽灵按钮 `ghostButton`、侧栏 `sidebar`、标题/副标题/芯片/提示标签等；控件圆角 8–12 px，滚动条细窄化；左侧栏底部版权标签 `QLabel#copyrightLabel`（`color: @DIM@; font-size:11px; padding:12px 6px 14px 6px; border-top:1px solid @BORDER@`，居中自动换行），文本 `© 2026 ferret@NJTech 版权所有`。
- **自绘换肤**：`GameCardDelegate::paint()` 统一取 `Theme::pal()`，不再散落硬编码暗色；`MainWindow` 连接 `Theme::Notifier::changed` 刷新网格视口。
- **即时切换与回滚**：`SettingsDialog` 「外观」分组下拉框选 `dark`/`light`，`currentIndexChanged` 调 `Theme::applyToApplication(qApp, mode)` 仅即时预览；`save()` 调用 `AppSettings::setTheme()` 写盘；`reject()`（取消/Esc/X）回滚到对话框打开时的主题并记录 `m_initialThemeIndex`。
- `applyDarkTitleBar(widget, bool dark)`：仅对顶层窗口（`isWindow()`）调用 `DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, dark ? TRUE : FALSE)`，失败回退属性 19（Win10 1809–1909），随后 `SetWindowPos(..., SWP_FRAMECHANGED | ...)` 强制非客户区重绘；`refreshTitleBars()` 在主题切换后刷新所有已显示顶层窗口；
- `installDarkTitleBars(app)`：安装应用级事件过滤器，凡 `QEvent::Show` 的顶层 `QWidget` 按当前主题自动应用，主窗口与所有对话框无需逐个调用；
- 截图接口 `QWidget::grab()` 不包含系统标题栏，因此自检通过 `DwmGetWindowAttribute(hwnd, 20, ...)` 分别回读 dark 主题 `dark=1`、light 主题 `light=0` 验证。

## 13. 界面层（`src/ui/`）

| 文件 | 职责与要点 |
|---|---|
| `MainWindow.{h,cpp}` | 主窗口：顶部标题/搜索框/排序/设置按钮；左侧状态列表（全部/已安装/未安装，带计数）与类型列表（ACT/RPG/SLG/SIM/AVG/PUZ/SPG/RTS/HGA，带计数）；中间 `QListWidget`（IconMode，`GameCardDelegate`，网格 186×250）；左侧栏底部 `QLabel#copyrightLabel` 显示 `© 2026 ferret@NJTech 版权所有`（类型列表下方，居中自动换行）；底部状态栏 `m_statusLabel` 显示总数/已安装/筛选数/`游戏目录：<displayPath>`/DOSBox-X 未下载提示。`initialize()` 先 `FirstRunDialog::ensureMetadata`，再加载安装记录并建列表。搜索 160 ms 防抖，按空格分词做 AND 匹配（简中/繁中/英文名、identifier、拼音首字母、类型码与中文标签）。排序支持默认（仓库顺序）/名称（`localeAwareCompare`）/年份新→旧/大小小→大/类型；`rebuildList()` 先按分组优先级「置顶(0) → 已安装(1) → 其他(2)」排序，置顶组与已安装组按仓库原顺序（`a < b`），其他组按当前排序模式；`onStoreChanged()` 调用 `rebuildList()` 使安装状态变化即时影响分组。单击已安装 → `launchGame`，未安装 → `openDetail`；右键菜单提供启动/详情/设置/打开目录/创建快捷方式/置顶或取消置顶/卸载（置顶调用 `AppSettings::setPinned` 后 `rebuildList()` 并刷新视口，tooltip 对置顶游戏追加「已置顶」）。`launchGame` 隐藏窗口→等待 `QProcess::finished`→备份存档→恢复窗口并提示备份数量。 |
| `GameCardDelegate.{h,cpp}` | 卡片自绘：圆角卡片、封面（未安装覆盖半透明暗层置灰）、右上状态芯片（已安装/未安装）、封面左上蓝色「置顶」角标（`AppSettings::isPinned`，`QColor(0x3f,0x7d,0xf0,235)` 圆角底 + 白字「置顶」）、封面左下类型芯片、下载中进度覆盖层（进度条 + 阶段 + 百分比）、两行标题（省略号截断）、底部年份/大小、选中/悬停边框。常量 `kItemW=186`、`kItemH=250`、`kCoverH=132`。 |
| `DetailDialog.{h,cpp}` | 详情弹窗（模态）：封面、标题、英文/繁体副标题、信息芯片（类型/年份/大小/安装状态）、操作说明、简介 `QTextBrowser`、下载进度区（进度条 + 取消下载 + 后台运行）、按钮区由 `refreshState()` 按状态重建：已安装 →「启动游戏」（默认焦点）/「游戏设置…」/「编辑配置…」/「创建快捷方式…」/「打开目录」/「卸载」；未安装 →「下载并启动」（默认焦点）/「仅下载」/「导入本地 zip…」；底部「关闭」。信号 `launchRequested`、`dataChanged`。`localZipFilter(gameName)` 构造 `QFileDialog` 名称过滤器：默认 `<游戏名> (*<游戏名>*.zip)`（包含匹配，只显示名称含该游戏的 zip），并附「全部 zip (*.zip)」兜底；会剔除游戏名中的 `*?[]();` 等过滤/通配符元字符以防解析破坏，`doImportLocalZip` 传入 `displayName()`；选中包仍由 `installLocalZip` 做 CRC + 解压 + 可执行文件校验。 |
| `SettingsDialog.{h,cpp}` | 设置弹窗：「外观」分组（下拉框 `m_themeCombo` 选 `dark`/`light`，`currentIndexChanged` 即时调 `Theme::applyToApplication` 预览，记录 `m_initialThemeIndex`）、路径（游戏/缓存/快捷方式/DOSBox-X，均以 `displayPath` 显示、`resolveInputPath` 解析，浏览按钮选择后转相对显示）、DOSBox-X 状态与下载按钮、「下载与导入」分组（复选框「保留下载的游戏压缩包」对应 `download/keepZips`，默认勾选；「导入 zip 目录…」选择目录后弹出 `DownloadDialog` 逐个校验安装，`onProgress` 更新状态并 `processEvents()`，取消按钮置位标志在文件间生效，结束后汇总成功/失败/未匹配/重复）、「默认显示参数」分组（`setMinimumWidth(760)`，两栏并排 `QHBoxLayout` + 各一个 `QFormLayout` 纵列、标签右对齐，不加标题/分隔线：左栏 显示模式/窗口分辨率/画面比例，右栏 鼠标/音效/CPU 速度/内存，以降低设置页高度）、动作按钮（刷新元数据、为全部已安装游戏创建快捷方式、打开游戏目录/缓存目录）。保存时把等于默认值的路径写空、写入 `keepZips` 与 `theme` 并 `ensureCoreDirs`；`reject()` 回滚即时预览的主题。 |
| `FirstRunDialog.{h,cpp}` | 首次引导弹窗 + `MetadataFetcher`。`ensureMetadata(parent)` 先尝试 `loadFromCache`，失败则弹窗让用户选择「开始下载」或「从本地导入…」。`MetadataFetcher::fetch` 顺序下载 `games.json`、`meta.json` 到 `cache/tmp`，分别校验后 `rename` 进缓存目录；`allowMetaFailure=true` 时允许 meta 失败并置 `metaMissing`。`importLocal` 校验本地 `games.json` 并复制到缓存，若同目录存在 `meta.json` 且校验通过一并复制。 |
| `GameSettingsDialog.{h,cpp}` | 单游戏显示参数覆盖：控件与全局设置相同；打开时 `optionsFor(identifier)`；保存 → `saveOverride` + `customConf=false` + 立即 `writeConf`；「恢复全局默认」→ `clearOverride` + `customConf=false` 并回填全局值。 |
| `ConfEditDialog.{h,cpp}` | conf 原文编辑（Consolas 等宽、不换行）：打开时读现有 conf 或现场 `buildConf`；「保存为自定义配置」写文件并置 `customConf=true`；「恢复默认生成」重新 `writeConf` 并置 `customConf=false`；提示文字显示 `displayPath(confPath)`。 |
| `DownloadDialog.{h,cpp}` | 通用模态进度对话框：标题、状态文本、进度条（`setProgress` 支持已知/未知总大小，`setIndeterminate`）、取消按钮（`setCancelVisible`）、`allowClose(false)` 时屏蔽关闭与 Esc/拒绝；用于 DOSBox-X 下载、元数据刷新等同步嵌套事件循环场景。 |

## 14. 程序入口与运行模式（`src/main.cpp`）

初始化顺序：`QApplication` → 设置组织名/应用名/版本（`DosGameLauncher` / `DosGameLauncher` / `1.0.0`）→ `CoInitializeEx(COINIT_APARTMENTTHREADED)`（`IShellLinkW` 需要）→ 字体 `Microsoft YaHei UI 9` → `Theme::applyToApplication(&app, Theme::fromName(AppSettings::instance().theme()))` → `Theme::installDarkTitleBars`。

命令行模式（按判断顺序）：

| 参数 | 行为 |
|---|---|
| `--selftest` | 无界面运行 `runSelfTest()`，写 `selftest.log` 到 exe 目录，返回 0/1 |
| `--launch "<identifier>"` | 快捷方式模式：加载缓存与安装记录，校验已安装，必要时确保 DOSBox-X，直接 `launch` 并等待退出，退出后 `backupSaves`；不创建主窗口 |
| （无模式参数） | `ensureCoreDirs()` → 创建主窗口 → `initialize()`（首次引导/加载元数据）→ `show()` → 进入事件循环 |
| `--shot <png>` | 开发用：主窗口显示 14 秒后 `grab()` 保存并退出 |
| `--shot-detail <id> <png>` | 开发用：渲染指定游戏详情弹窗，5 秒后截图 |
| `--shot-firstrun <png>` / `--shot-settings <png>` | 开发用：渲染首次引导 / 设置弹窗，2.5 秒后截图 |

`--launch` 模式不调用 `ensureCoreDirs`，但 `loadFromCache` 失败会提示先打开启动器完成首次下载；元数据缓存路径由 `settings.ini` 决定，因此快捷方式与主程序共享配置。

## 15. 自检（`SelfTest.cpp`）

`--selftest` 在程序目录内真实执行完整链路并把 `[ OK ]/[FAIL]` 记录写入 `selftest.log`，`failures=0` 返回 0。检查项：

1. 路径显示：`cache` 相对显示、`dosbox\dosbox-x.exe` 相对显示、`C:\Windows` 完整显示、相对输入 `games` 解析为 `<app>/games`；
2. 主题：`AppSettings::setTheme("light"/"dark")` 写入/恢复（`[ui] theme`，默认 dark 留空）→ `styleSheet(Dark)` 与 `styleSheet(Light)` 配色不同 → 临时顶层窗口 `applyDarkTitleBar(probe, true)` 后 `DwmGetWindowAttribute(..., 20, ...)` 回读 `dark=1`，`applyDarkTitleBar(probe, false)` 回读 `light=0`；
3. 置顶记录：`AppSettings::setPinned("仙剑奇侠传", true)` → `isPinned` 为 true → `setPinned(..., false)` 为 false → 恢复原 `[pins]` 列表并 `sync()`（确认不写出 `games=@Invalid()`）；
4. 元数据：下载 + 校验（`MetadataFetcher::fetch`）→ `loadFromCache` → 数量 ≥ 1800 → 存在「仙剑奇侠传」且拼音为 `xjqxc`、`binaryJsDos` 以 `.zip` 结尾、简介非空 → 首条为仓库首条（顺序保持）；
5. DOSBox-X：`downloadAndInstall`（校验/解压/可复用已有 zip）→ `isInstalled`；
6. 游戏包：下载安装「吃豆人初代」→ `install.json` 记录、游戏目录存在 → 下载的 zip 已保留到 `cache/zips/<binaryJsDos>` → `importZipDirectory(cache/zips)` 重新导入并断言 `imported` 包含该游戏 → 把保留包复制到中文目录 `cache/tmp/导入测试目录/吃豆人初代.zip`，断言 `verifyArchive` 通过且 `importZipDirectory` 能导入（覆盖中文目录 + 中文文件名路径）；
7. 配置生成：`buildConf` 含 `mount c `、`[autoexec]`、启动命令基名 → `writeConf`；
8. DOSBox-X 实跑：用生成配置替换 autoexec 为 `echo selftest-ok > st.txt` 与 `exit`，`-noconsole -conf` 运行并在 30 秒内以 0 退出，检查 `st.txt` 内容后删除；
9. CD 镜像游戏「1942特种部队」：下载（若未安装）并生成配置，断言 `imgmount d "` 与 `cd.iso` 存在（bundle autoexec 改写）；
10. 快捷方式：在 `selftest_shortcuts/` 创建 `.lnk` 与 `.ico`（> 500 字节）后删除临时目录；
11. 存档备份：向游戏根目录写 `SAVE.DAT` → `backupSaves` → 检查 `saves/<游戏名>/SAVE.DAT` → 清理；
12. 本地 zip 导入名称过滤：`DetailDialog::localZipFilter("大航海时代2")` 返回 `大航海时代2 (*大航海时代2*.zip);;全部 zip (*.zip)`，含游戏名包含匹配与「全部 zip」兜底；含 `*?[]();` 的游戏名会被剔除元字符，避免破坏过滤串解析；
13. 负向测试：伪造损坏 zip → `ZipUtil::verifyArchive` 必须返回 false。

注意：自检会在当前程序目录产生真实缓存、`games/` 安装、`dosbox/` 与 `data/` 记录，发布前应使用干净的发布副本运行，或运行后清理这些运行时目录。

## 16. 磁盘文件格式汇总

| 文件 | 位置 | 格式 | 写入方 |
|---|---|---|---|
| `settings.ini` | `data/` | INI（`paths/*`、`display/*`） | `AppSettings` |
| `install.json` | `data/` | JSON 对象：identifier → `{dirName, rootRel, executable, sizeBytes, installedAt, customConf}` | `InstallStore::save` |
| `overrides.json` | `data/` | JSON 对象：identifier → `DisplayOptions` 7 字段 | `ConfigGenerator::saveOverride` |
| `manifests/<ascii>.json` | `data/manifests/` | JSON 对象：相对路径 → `[size, mtimeMs]`（紧凑格式） | `InstallStore::recordManifest` |
| `confs/<ascii>.conf` | `data/confs/` | DOSBox-X INI + `[autoexec]`，UTF-8，头部两行 `#` 注释 | `ConfigGenerator::writeConf` / `ConfEditDialog` |
| `icons/<ascii>.ico` | `data/icons/` | ICO 容器，PNG 条目 256/64/48/32/16 | `ShortcutManager::ensureIcon` |
| `games.json` | `cache/` | 仓库元数据 | `MetadataFetcher` |
| `meta.json` | `cache/` | 简介/封面/下载地址 | `MetadataFetcher` |
| `covers/<key>` | `cache/covers/` | webp/png 等原图 | `CoverCache` |
| `zips/<binaryJsDos>` | `cache/zips/` | 保留下载的游戏 zip（默认开启，文件名即下载时的文件名；跨卷时复制落盘） | `DownloadManager::finishTempZip` |
| `saves/<游戏名>/...` | `saves/` | 游戏目录内相对路径的存档副本 | `InstallStore::backupSaves` |
| `selftest.log` | 程序目录 | 自检日志（UTF-8） | `runSelfTest` |

## 17. 扩展与维护指南

### 17.1 更换/新增下载源

修改 `src/Net.cpp` 中 `Urls::*` 的返回列表即可；`DownloadJob` 会按顺序回退，无需改动调用方。若新增需要校验的固定版本二进制，需同步更新 `Urls::dosboxX*` 与 `DosBoxManager::verifyAndExtract` 中的期望值（或抽为常量）。GitHub 加速前缀集中在匿名命名空间 `kGhProxy`。

### 17.2 新增显示选项

1. `Models.h` 的 `DisplayOptions` 加字段与默认值；
2. `AppPaths.cpp` 的 `globalDisplay()` / `setGlobalDisplay()` 增加 `QSettings` 读写；
3. `ConfigGenerator.cpp` 的 `optionsFor()`、`saveOverride()` 与 `buildConf()` 中写入对应 DOSBox-X 键；
4. `SettingsDialog` 与 `GameSettingsDialog` 增加控件（两处布局与 `loadFrom`/`save` 逻辑相似，可考虑后续抽取公共表单组件）；
5. `SelfTest` 可补充对应断言。

### 17.3 新增游戏元数据字段

`MetadataStore::loadFromCache` 的 `makeGame` 中读取并填入 `Game`；若需展示，更新 `GameCardDelegate::paint` 或 `DetailDialog`。若 `games.json` 结构变化，同步调整 `validateGamesJson`。

### 17.4 升级 DOSBox-X 版本

从新 release 的 portable zip 获取文件大小与 SHA-256，更新 `Urls::dosboxX()` 中的版本/文件名、`dosboxXSha256()`、`dosboxXSize()`；若压缩包内目录结构变化，调整 `DosBoxManager::verifyAndExtract` 的 `extractSubdir` 前缀。升级后删除旧的 `dosbox/` 并重跑 `--selftest`。

### 17.5 升级 Qt / 编译器

修改 `CMakeLists.txt` 中 `find_package(Qt6 6.8 ...)` 最低版本与默认 `CMAKE_PREFIX_PATH`；`.pro` 无需改版本号；更新 `build.bat` / `qmake_build.bat` 默认 `QT_DIR`、`MINGW_BIN`、`CMAKE_BIN`；重新 `windeployqt`。

### 17.6 新增界面

对话框继承 `QDialog`，构造时 `setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint)`；暗色标题栏由全局事件过滤器自动处理；样式优先用 `Theme.h` 的 objectName（`primaryButton`、`ghostButton`、`dangerButton`、`hintLabel` 等），避免在代码里散落硬编码颜色；路径展示统一走 `AppPaths::displayPath`，用户输入统一走 `resolveInputPath`。

### 17.7 编码约定

- 源文件 UTF-8（无 BOM），字符串字面量一律 `QStringLiteral(...)` 或 `QString::fromUtf8`；
- 带 `Q_OBJECT` 的新头文件必须同时加入 `CMakeLists.txt` 的 `APP_SOURCES` 与 `.pro` 的 `HEADERS`（否则 moc 不会处理，链接时报 vtable/staticMetaObject 未定义）；
- 中文界面文案直接写简体中文；错误信息面向用户可读，避免暴露内部枚举值；
- 阻塞式流程（`DownloadJob` + `QEventLoop`）只用于首启/自检/对话框内的一次性操作，游戏包下载与解压走异步信号。

## 18. 故障排查

| 现象 | 排查方向 |
|---|---|
| 启动即退出 / 提示缓存不可用 | 检查 `cache/games.json`、`cache/meta.json` 是否存在且通过校验；首次启动需联网下载或「从本地导入…」；若改过缓存目录，确认 `settings.ini` 中路径有效 |
| 元数据下载失败 | `api.dos.lol` / `raw.githubusercontent.com` 不可达；可稍后「设置 → 刷新元数据」重试；`games.json` 经 `gh-proxy.org` 加速，失败自动回退直连 |
| 游戏下载失败 | 查看详情弹窗错误：`binary.dos.lol` 三个镜像均失败、或 zip 损坏被 CRC 拒绝；可换网络重试或手动下载 zip 后用「导入本地 zip…」；已成功下载的包保留在 `cache/zips/`，可直接用「设置 → 导入 zip 目录…」批量重装/迁移 |
| 导入 zip 目录时提示「无法打开压缩包」 | 旧版本 miniz 窄字符 `fopen` 无法打开含中文的路径（如 `大航海时代2.zip` 或中文程序目录）；当前版本 `ZipUtil` 已改用 `_wfopen` + `mz_zip_reader_init_cfile` 并流式写入 `QFile`，中文文件名/中文目录均可正常校验与导入。若仍出现，检查文件是否被其他程序独占占用或权限不足 |
| 导入 zip 目录时大量「未匹配」 | 文件名必须与 `meta.json` 中某款游戏的 `binary_jsdos`（如 `<hash>.zip`，即本程序下载/保留的命名）或 `<游戏名>.zip` 完全一致（不区分大小写）；可在详情弹窗用「导入本地 zip…」指定任意文件名手动导入；若 `meta.json` 缺失则只能按 `<游戏名>.zip` 匹配 |
| 想关闭 zip 保留 | 「设置 → 下载与导入」取消勾选「保留下载的游戏压缩包」并保存（写入 `data/settings.ini` 的 `[download] keepZips=false`）；已保留在 `cache/zips/` 的旧包不会自动删除，可手动清理 |
| 启动游戏报 DOSBox-X 准备失败 | 检查 `dosbox/dosbox-x.exe` 是否存在（>1 MB）；可「设置 → 下载 DOSBox-X」重试，或手动下载便携版并指定 `dosbox-x.exe` 路径；查看 `cache/tmp/dosbox-x-portable.zip` 是否残留（损坏会被自动删除重下） |
| 游戏黑屏/启动命令不对 | 打开 `data/confs/<ascii>.conf` 查看 `[autoexec]`；用「编辑配置…」调整并保存为自定义配置；或先「恢复默认生成」再试 |
| 中文路径/游戏无法运行 | 游戏安装目录固定为 `games/g<md5>` 纯 ASCII；检查 `cacheDir`/`gamesDir` 是否被设到含中文或权限受限的位置；确认 `shortPath` 能取到 8.3 路径（部分卷禁用 8.3 时 `-conf` 可能仍含中文） |
| 快捷方式图标空白/不对 | 删除 `data/icons/<ascii>.ico` 后重新创建；封面未下载时会生成渐变色占位图标 |
| 存档未备份 | 确认 `saves/<游戏名>/` 是否可写；备份基于安装时清单的 size+mtime 差异，若游戏未改动任何文件则不会产生备份；`saves/` 固定位于程序目录，不随 `games/` 移动 |
| 编译报找不到 Qt | 设置 `QT_DIR` 后运行 `build.bat`，或手动传 `-DCMAKE_PREFIX_PATH=<Qt 套件目录>`；确认套件含 `bin\windeployqt.exe` 与 `Qt6Config.cmake` |
| 编译报 moc 相关未定义符号 | 新加的 `Q_OBJECT` 头文件未加入 `CMakeLists.txt` 的 `APP_SOURCES` / `.pro` 的 `HEADERS` |
| qmake 构建找不到 `dwmapi` | 确认 MinGW 的 `libdwmapi.a` 可用（`LIBS += -ldwmapi`）；缺失时链接系统 `dwmapi.dll` 的导入库 |
| 设置里路径显示成完整路径 | 仅当路径位于程序目录之外才会显示完整路径；位于程序目录内应显示相对路径（如 `games`），这是预期行为 |

## 19. 已知限制与设计取舍

1. **第三方源依赖**：游戏包/封面/简介依赖 `dos.lol` 生态，元数据与 DOSBox-X 依赖 GitHub（经 `gh-proxy.org` 加速）。源失效时可用本地导入或手动指定 DOSBox-X；未实现可配置镜像列表 UI（代码层 `Urls` 即扩展点）。
2. **不做整包 SHA-256**：`binary.dos.lol` 的 jsdos 重打包版本与 `games.json` 中的 sha256 不一致，因此改用「全包 CRC + 逐条 CRC + 可执行文件存在」的完整性校验；固定版本的 DOSBox-X 仍做严格 SHA-256。
3. **配置改写为启发式**：`rewriteAutoexec` 覆盖 `mount`/`imgmount`/`./` 相对路径的常见写法；极少数游戏的自定义启动脚本可能需要通过「编辑配置…」手工修正。
4. **拼音首字母**：GB2312 边界法只覆盖一级汉字，多音字按默认读音；不支持全拼检索。
5. **存档检测基于 size+mtime**：若游戏修改文件但保持大小与修改时间不变（极罕见）不会被识别；备份为覆盖式，不保留历史版本；`saves/` 不随 `games/` 目录迁移。
6. **Windows 10 专用**：暗色标题栏依赖 DWM 属性 20/19，ICO 使用 PNG 条目（Vista+），路径与快捷方式使用 Win32 API；未适配其他平台。
7. **未做单实例限制**：可同时运行多个游戏，下载任务按 identifier 在进程内去重；多开启动器时 `install.json` 为最后写入者生效。
8. **首次元数据下载为阻塞式进度**：`MetadataFetcher::fetch` 使用嵌套事件循环，下载期间主界面未显示；这是首启/设置页的一次性操作，实现简单可靠。
9. **zip 保留与目录导入**：`cache/zips/` 只保留下载成功且解压成功的游戏包，校验/解压失败的损坏包会被删除；关闭保留后安装完即删，旧包不自动清理。目录导入按文件名匹配（`binary_jsdos` 或 `<identifier>.zip`），不递归子目录，也不会把源 zip 复制到 `cache/zips/`；批量导入期间界面以嵌套事件循环 + `processEvents()` 保持响应，取消只在两个文件之间生效。

## 20. 第三方组件与许可

- **miniz 3.0.2**（`third_party/miniz/`）：公有领域（Unlicense 双许可 MIT），单文件 zlib/zip 实现，仅使用其中的 zip 读取、CRC 校验与解压；`miniz_export.h` 为工程补充的最小导出宏头文件。
- **DOSBox-X**（运行时下载，不随源码分发）：GPL-2.0，作为独立可执行文件由启动器以子进程方式调用，不进行链接。
- **Qt 6.8.4**：LGPL-3.0（动态链接，`windeployqt` 部署运行库）。
- 游戏数据与封面版权归原仓库及各游戏权利人所有，本工具仅做启动与下载封装。

## 21. 开发文档与 Doxygen API 文档

- 技术选型依据、实现原理、文件格式字段级规范、关键流程时序与 Qt/C++ 机制速览见 [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md)（本文侧重工程结构、构建与维护，两者互补）。
- 源码已按 Doxygen 风格注释（`/** @brief ... @param ... @return ... */`），根目录提供 `Doxyfile`（`OUTPUT_LANGUAGE = Chinese`、`UTF-8`、仅 HTML、排除构建目录与 `third_party`）。生成命令：

```bat
doxygen Doxyfile
rem 或指定本机路径：D:\Dev\doxygen\doxygen.exe Doxyfile
```

生成的 HTML 位于 `docs/doxygen/html/index.html`，该目录已加入 `.gitignore` 不入库。
