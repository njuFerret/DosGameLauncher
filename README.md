# 中文 DOS 游戏启动器（DosGameLauncher）

![Qt](https://img.shields.io/badge/Qt-6.8.4-41CD52?logo=qt&logoColor=white)
![Windows](https://img.shields.io/badge/Windows-10%20x64-0078D6?logo=windows&logoColor=white)
![License](https://img.shields.io/badge/License-MIT-yellow.svg)
![Build](https://img.shields.io/badge/build-GitHub%20Actions-2088FF?logo=githubactions&logoColor=white)

面向 Windows 10 的绿色便携启动器：展示 [rwv/chinese-dos-games](https://github.com/rwv/chinese-dos-games) 的 1898 款中文 DOS 游戏，点击游戏图标即自动生成 DOSBox-X 配置并直接运行游戏；支持在指定目录创建快捷方式。

**快速入口**：[下载便携包](#下载) · [使用说明](#使用) · [从源码构建](#从源码构建) · [工程文档](ENGINEERING.md) · [需求决策记录](docs/decisions.md)

- 技术栈：Qt 6.8.4（C++17，Widgets + Network + Concurrent），MinGW 13.1.0；同时提供 **CMake**（`CMakeLists.txt`）与 **qmake**（`DosGameLauncher.pro`）两套工程文件
- 交付形态：绿色便携目录 `dist/DosGameLauncher/`（免安装）；预编译压缩包 `DosGameLauncher-win64-portable-<tag>.7z` 在本仓库 **Releases** 页面提供下载（7z 格式，用 7-Zip 解压）
- 界面：**dark（深色）/ light（浅色）双主题可切换**，默认 dark；light 为 Qt Creator Light 2024 风格浅色配色，标题栏随主题切换（DWM immersive dark mode，主窗口与所有对话框统一）；切换在「设置 → 外观」即时预览，保存生效、取消回滚
- 程序图标：蓝色圆角 DOS 窗口 + 亮绿 `C:\>` 提示符 + 彩色游戏手柄（经典蓝窗 · 深色底板），已内嵌 exe，窗口标题栏、任务栏与资源管理器统一显示
- 依赖：Windows 10 x64；运行时零依赖（Qt 运行库已随包部署）
- 文档：用户使用说明见本文件；架构、模块、算法、文件格式与扩展方法见 **[ENGINEERING.md](ENGINEERING.md)**；需求决策记录见 [docs/decisions.md](docs/decisions.md)；授权与第三方声明见 [LICENSE](LICENSE) 与 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)

![主界面（dark）](docs/screenshots/main.png)

![主界面（light）](docs/screenshots/main_light.png)

## 下载

到本仓库 **Releases** 页面下载最新便携包 `DosGameLauncher-win64-portable-<tag>.7z`（如 `DosGameLauncher-win64-portable-v1.0.0.7z`），用 7-Zip 解压后双击 `DosGameLauncher.exe` 即可运行。每次 CI 成功构建也会产出 workflow Artifact，供开发预览。

## 使用

1. 从 [Releases](#下载) 下载最新便携包，用 7-Zip 解压，双击 `DosGameLauncher.exe`。
2. **首次启动**会提示下载游戏目录数据（`games.json` + `meta.json`，约 2.4 MB）到 `cache/`，带进度条；也支持「从本地导入…」。之后每次启动直接从缓存导入，不再联网拉元数据。
3. 主界面：
   - 全部 1898 款游戏以封面卡片展示，**未安装的置灰**；左侧按状态（全部/已安装/未安装）和类型筛选；顶部搜索框支持中文名（简/繁）、英文名、标识符、类型、**拼音首字母**（如 `xjqxz` → 仙剑奇侠传），可与筛选叠加；支持按名称/年份/大小/类型排序。
   - **点击已安装游戏图标 → 直接启动**（启动器隐藏，游戏退出后自动恢复并备份存档）。
   - **点击置灰图标 → 详情弹窗**：名称、类型、年份、大小、简介、操作说明，按钮「下载并启动 / 仅下载 / 导入本地 zip…」；下载显示进度，可取消或后台运行。「导入本地 zip…」弹出的文件对话框默认按当前游戏名过滤（只显示 `*<游戏名>*.zip`，如 `*大航海时代2*.zip`），省去在大量 zip 中目测筛选，可下拉切换「全部 zip (*.zip)」；选中后仍做 CRC 校验与解压。
   - 右键菜单：启动、查看详情、游戏设置、打开目录、创建快捷方式、**置顶 / 取消置顶**、卸载。
   - **置顶与排序**：被置顶的游戏封面左上角显示蓝色「置顶」角标，始终排在最前；未置顶时优先排列已安装游戏，置顶组与已安装组均按仓库原顺序，其余按所选排序模式（名称/年份/大小/类型）。置顶状态持久化在 `data/settings.ini` 的 `[pins]` 段，重启后保留。
   - 左侧栏底部固定显示版权声明 `© 2026 ferret@NJTech 版权所有`（类型列表下方的空白区域）；底部状态栏显示游戏总数、已安装数与游戏目录。
   - **主题切换**：「设置 → 外观 → 界面主题」可选 `dark（深色）` 或 `light（浅色）`，切换立即预览（含卡片、对话框与标题栏），点「保存」写入 `data/settings.ini` 的 `[ui] theme`，点「取消」恢复原主题；默认 `dark`（ini 留空）。
4. 首次启动游戏时若 `dosbox/dosbox-x.exe` 不存在，会自动下载 DOSBox-X 便携版（约 44 MB）并校验后解压到 `dosbox/`。
5. 桌面快捷方式：详情弹窗或右键「创建快捷方式…」可另选目录；「设置 → 为全部已安装游戏创建快捷方式」可一键批量生成到快捷方式目录（默认桌面）。`.lnk` 指向 `DosGameLauncher.exe --launch "<游戏标识>"`，双击直达游戏、不显示启动器窗口，图标由封面生成 `.ico`。
6. **游戏压缩包保留与批量导入**：
   - 下载的游戏 zip 安装成功后默认保留到 `cache\zips\`，文件名就是下载时的文件名（如 `<hash>.zip`），可用于离线备份或迁移；可在「设置 → 下载与导入」取消勾选「保留下载的游戏压缩包」关闭保留（关闭后安装完即删除临时包）。
   - 「设置 → 下载与导入 → 导入 zip 目录…」可选择任意目录，把其中所有 `.zip` 批量导入：文件名需与某款游戏的下载包名（`meta.json` 的 `binary_jsdos`）或 `<游戏名>.zip` 一致，逐个做 CRC 校验并解压安装，显示进度、可取消，结束后汇总成功/失败/未匹配/重复数量。

## 路径显示规则

- 位于程序目录内的路径一律显示为相对路径：`<程序目录>\cache` → `cache`，`<程序目录>\games` → `games`，`<程序目录>\dosbox\dosbox-x.exe` → `dosbox\dosbox-x.exe`；状态栏、设置页、首次引导、卸载/快捷方式提示均如此。
- 只有用户显式设置了程序目录以外的位置（如桌面 `<用户目录>\Desktop` 或 `D:\DOSGames`）时才显示完整路径。
- 设置页输入同样支持相对路径：填 `games` 即等于 `<程序目录>\games`，填绝对路径则按绝对路径生效。

## 目录结构（程序目录）

```
DosGameLauncher/
├─ DosGameLauncher.exe      # 主程序
├─ Qt6*.dll / platforms / imageformats / tls / ...   # Qt 运行库
├─ cache/                      # 元数据与封面缓存（可改路径）
│  ├─ games.json               # 仓库元数据（1898 款）
│  ├─ meta.json                # 简介 / 封面 hash / 下载地址
│  ├─ covers/                  # 按需下载的封面（webp，已验证可解码）
│  ├─ zips/                    # 保留下载的游戏压缩包（默认开启，文件名即下载时的 hash 名）
│  └─ tmp/                     # 下载临时文件
├─ games/                      # 游戏目录（默认 <程序目录>\games，可改）
│  └─ g<md5前10位>/            # 每个游戏一个 ASCII 短目录，规避 DOSBox 非 ASCII 路径问题
├─ dosbox/                     # DOSBox-X 便携版（缺失时自动下载）
├─ data/                       # 配置与状态
│  ├─ settings.ini             # 设置（目录、全局显示参数、[download] keepZips、[pins] 置顶列表、[ui] theme）
│  ├─ install.json             # 已安装列表（含 customConf 标记）
│  ├─ overrides.json           # 单游戏显示参数覆盖
│  ├─ confs/<ascii>.conf       # 每游戏生成的 DOSBox-X 配置
│  ├─ manifests/<ascii>.json   # 安装时文件清单（用于识别存档变化）
│  └─ icons/<ascii>.ico        # 由封面生成的快捷方式图标
└─ saves/<游戏名>/             # 存档备份（游戏退出、卸载时自动同步）
```

## 配置自动生成

- 下载的 jsdos 包自带 `.jsdos/dosbox.conf`，其中的 `[autoexec]`（`mount`、`imgmount`、启动命令）会被改写为绝对路径后写入 `data/confs/<ascii>.conf`；没有 bundle 配置的本地 zip 则按 `games.json` 的 `executable` / `img` / `floppy` 生成默认 `autoexec`（`mount c`、必要时 `imgmount d ... -t iso`、启动、`exit`）。
- 显示参数：窗口 1024×768、保持 4:3、自动锁鼠标、`cycles=auto`、音效开；`Alt+Enter` 可随时切全屏。设置页可改全局默认；每款游戏在详情弹窗「游戏设置…」可单独覆盖（写入 `overrides.json`）。
- 「编辑配置…」可直接改 conf 原文并保存为自定义配置（之后不再被自动覆盖）；「恢复默认生成」可回到自动生成。

## 下载与校验（所有下载文件均校验）

| 文件 | 来源 | 校验方式 |
|---|---|---|
| `games.json` | `raw.githubusercontent.com/rwv/chinese-dos-games`（经 `gh-proxy.org` 加速，失败回退直连） | JSON 解析 + 结构校验（`games` 对象、≥1000 款、每条含 identifier/executable） |
| `meta.json` | `api.dos.lol/v1/games`（备用 `api-workers.dos.lol`） | JSON 解析 + 结构校验（`games` 数组、≥1000 款、含 binary_jsdos） |
| 封面 | `images.dos.lol/<hash>.webp`（备用 `0.images.dos.lol`、仓库 `img/` 经加速） | `QImageReader` 实际解码成功，失败即删除并标记 |
| 游戏包 zip | `binary.dos.lol/<hash>.zip`（备用 `0.` / `1.` 子域） | miniz 全包 CRC 校验（`_wfopen` + `mz_zip_reader_init_cfile` + `mz_zip_validate_archive`，兼容中文路径）→ 解压（逐条 CRC，回调写 `QFile`）→ 确认可执行文件存在 → 记录安装清单；损坏包被拒绝 |
| 本地导入 zip | 用户自选（详情弹窗「导入本地 zip…」或设置页「导入 zip 目录…」批量导入） | 同上（CRC 校验 + 解压 + 可执行文件检查） |
| DOSBox-X 便携版 | `dosbox-x-v2026.12.01/dosbox-x-mingw64-2026.12.01-portable.zip`（经 `gh-proxy.org`，失败回退直连） | 文件大小（46646768 字节）+ **SHA-256**（`a4d49ae9…9d87f`）+ zip CRC + 解压后 `dosbox-x.exe` 存在 |

## 存档

- 安装后记录文件清单（大小 + 修改时间）；游戏退出与卸载时，把新增/改动的文件复制到 `<程序目录>\saves\<游戏名>\`（保留相对路径）。
- 卸载时先备份存档再删除游戏目录。

## 从源码构建

### 环境要求

- Windows 10 x64
- Qt 6.8.x（含 MinGW 64-bit 套件、Widgets / Network / Concurrent / Svg）
- MinGW 13.1.0、CMake ≥ 3.21、Ninja、7-Zip（打包发布时用）

### 环境变量配置（工具不在默认位置时设置）

`build.bat` 与 `qmake_build.bat` 按以下优先级定位工具：**环境变量 → 常见安装路径探测 → 系统 PATH**。多数情况下直接运行脚本即可；若 Qt / MinGW / CMake 装在其他位置，用环境变量指定（无需改脚本）：

```bat
set QT_DIR=C:\Qt\6.8.4\mingw_64
set MINGW_BIN=C:\Qt\Tools\mingw1310_64\bin
set CMAKE_BIN=C:\Program Files\CMake\bin
build.bat
```

| 变量 | 含义 | 探测时的常见默认位置 |
|---|---|---|
| `QT_DIR` | Qt 套件目录（含 `bin\qmake.exe`、`bin\windeployqt.exe`）；CMake 也认 `CMAKE_PREFIX_PATH` | `C:\Qt\6.8.*\mingw_64` |
| `MINGW_BIN` | MinGW 工具目录（含 `g++.exe`、`mingw32-make.exe`、`windres.exe`） | `C:\Qt\Tools\mingw1310_64\bin`、`C:\mingw64\bin`、`C:\msys64\mingw64\bin` |
| `CMAKE_BIN` | CMake 目录（含 `cmake.exe`、`ninja.exe`） | `C:\Program Files\CMake\bin`、`C:\Qt\Tools\CMake_64\bin` |

要永久生效，可在「系统属性 → 高级 → 环境变量」中新建上述变量；也可在 CMake 命令行直接用 `-DCMAKE_PREFIX_PATH="..."` 指定 Qt 路径。

### CMake 一键构建（推荐）

```bat
build.bat
```

脚本会配置、编译并把 Qt 运行库一起部署到 `dist\DosGameLauncher\`。等价手动命令（按你的 Qt 安装路径调整）：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.4/mingw_64" -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build
windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime dist/DosGameLauncher/DosGameLauncher.exe
```

### 自检

```bash
dist/DosGameLauncher/DosGameLauncher.exe --selftest
```

无界面运行完整链路并把结果写入 `dist/DosGameLauncher/selftest.log`：相对路径显示规则、主题设置写入/恢复（`settings.ini [ui] theme`）、dark/light 两套 QSS 差异、dark 暗色标题栏与 light 亮色标题栏（DWM 属性回读验证）、置顶记录写入/移除（`settings.ini [pins]`）、元数据下载/校验/加载、拼音首字母、DOSBox-X 下载/SHA-256/CRC/解压（已下载的包可复用）、游戏包下载/保留/目录批量导入、中文路径/中文文件名 zip 校验与导入、配置生成（含 CD 镜像 `imgmount` 改写）、DOSBox-X 实际挂载运行并退出、`.lnk` 与 `.ico` 生成、存档备份、损坏压缩包拒绝。返回码 0 表示全部通过。

### 使用 qmake 构建（与 CMake 等价的另一套工程文件）

`DosGameLauncher.pro` 包含全部源码、头文件、miniz 与链接库（`shell32 ole32 uuid advapi32 dwmapi`），可直接用 Qt Creator 打开，或命令行：

```bat
qmake_build.bat
```

等价手动命令（按你的 Qt / MinGW 安装路径调整）：

```bat
set PATH=C:\Qt\6.8.4\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;%PATH%
C:\Qt\6.8.4\mingw_64\bin\qmake.exe DosGameLauncher.pro
C:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe -j4
C:\Qt\6.8.4\mingw_64\bin\windeployqt.exe --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime dist_qmake\DosGameLauncher.exe
```

产物在 `build_qmake\DosGameLauncher.exe`，部署目录为 `dist_qmake\`。

### 其他命令行参数

- `--launch "<游戏标识>"`：快捷方式模式，直接启动游戏（不显示主窗口），退出后备份存档。
- `--shot <png>` / `--shot-detail <标识> <png>` / `--shot-firstrun <png>` / `--shot-settings <png>`：开发用界面渲染截图。

## 源码结构

```
src/
├─ main.cpp                 入口（GUI / --launch / --selftest / 截图）
├─ AppPaths.{h,cpp}         路径与设置（settings.ini）
├─ Models.h                 Game / InstalledGame / DisplayOptions
├─ MetadataStore.{h,cpp}    games.json + meta.json 加载、校验、合并、保持仓库顺序
├─ Pinyin.{h,cpp}           GB2312 边界法拼音首字母
├─ Net.{h,cpp}              DownloadJob（多镜像回退、进度、.part 原子落盘）、URL 表
├─ ZipUtil.{h,cpp}          miniz 封装：全包 CRC 校验、解压、子目录解压（防路径穿越）
├─ InstallStore.{h,cpp}     安装记录、清单、存档备份
├─ ConfigGenerator.{h,cpp}  DOSBox-X 配置生成与 autoexec 路径改写、单游戏覆盖
├─ CoverCache.{h,cpp}       封面懒加载（磁盘/内存缓存、并发去重、占位图）
├─ DownloadManager.{h,cpp}  游戏包下载→校验→解压→安装（工作线程）
├─ DosBoxManager.{h,cpp}    DOSBox-X 获取/校验/启动
├─ ShortcutManager.{h,cpp}  .lnk（IShellLinkW）与多尺寸 PNG-ICO 生成
├─ SelfTest.{h,cpp}         --selftest
├─ Theme.{h,cpp}            dark/light 双主题 QSS 与调色板、标题栏切换（DwmSetWindowAttribute）、主题变更通知
└─ ui/                      主窗口、卡片委托、详情弹窗、设置、首次引导、游戏设置、配置编辑、下载对话框
assets/                     程序图标（app_icon.svg / app.ico / app.qrc / app.rc）
tools/gen_icon.cpp          图标生成工具（离线，生成多尺寸 PNG-ICO）
third_party/miniz/          miniz 3.0.x（公有领域，zip 解压/CRC）
CMakeLists.txt              CMake 工程文件
DosGameLauncher.pro         qmake 工程文件（与 CMakeLists.txt 等价）
build.bat                   CMake + Ninja + windeployqt 一键构建
qmake_build.bat             qmake + mingw32-make + windeployqt 一键构建
.github/workflows/          GitHub Actions 自动构建与发版
.github/workflows/toolchain_version.txt   CI 工具链版本配置（Qt / LLVM / MinGW 版本与下载源）
README.md                   本文件
ENGINEERING.md              详细工程说明（架构、模块、算法、文件格式、扩展指南）
docs/DEVELOPMENT.md         开发文档（技术原理、文件格式字段级规范、关键流程时序、Qt/C++ 机制速览）
docs/decisions.md           需求盘问决策记录
docs/screenshots/           界面截图
Doxyfile                    Doxygen 配置（生成中文 HTML API 文档）
LICENSE                     MIT 许可证
THIRD_PARTY_NOTICES.md      第三方组件与授权说明
.gitignore                  忽略构建产物与运行时目录
```

### CI 工具链版本配置

GitHub Actions 从 [njuFerret/qt6_mingw_build](https://github.com/njuFerret/qt6_mingw_build) 的预编译发布中获取与之配套的 Qt 与 MinGW 工具链（保证 CRT/ABI 一致）。所用版本集中写在 `.github/workflows/toolchain_version.txt`（`key=value` 格式，仿照该库的 `libraries_version.txt`）：`qt`、`llvm`、`mingw`、`mingw_link_prefix`、`qt_repo`。日后升级 Qt 或编译器只需修改此文件，无需改动 `.github/workflows/build.yml`；注意 `qt` 须与 Release `qt-v<qt>` 中 `<qt>_llvm-<llvm>_<mingw>.7z` 的文件名一致。

### 从仓库源码编译

直接 `git clone` 本仓库（或下载 Source code 归档），解压到任意**纯英文**路径（避免编译工具链对中文路径的兼容问题），然后按上文「[从源码构建](#从源码构建)」设置 `QT_DIR` / `MINGW_BIN` / `CMAKE_BIN`（或使用自动探测）并运行 `build.bat` / `qmake_build.bat`。仓库不含任何 `build/`、`dist/`、运行时数据。

### 开发文档与 API 文档生成

- 技术原理、文件格式字段级规范、关键流程时序与 Qt/C++ 机制速览见 [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md)；工程结构与扩展维护见 [`ENGINEERING.md`](ENGINEERING.md)。
- 源码已按 Doxygen 风格注释，安装 Doxygen 后在仓库根目录执行 `doxygen Doxyfile`（本机如 `D:\Dev\doxygen\doxygen.exe Doxyfile`），即可在 `docs/doxygen/html/index.html` 生成中文 HTML API 文档；生成目录已加入 `.gitignore`，不入库。

## 已知限制

1. 下载源依赖第三方站点（`dos.lol` 生态与 `gh-proxy.org` 加速）；源失效时可在「设置 → 刷新元数据」重试，或用「导入本地 zip…」离线安装；DOSBox-X 可在设置中手动指定路径。
2. jsdos 包内的 `autoexec` 对绝大多数游戏有效，个别游戏若参数不合适可用「编辑配置…」手动调整。
3. 拼音首字母按 GB2312 排序边界推断，多音字可能取到非预期读音（如「传」取 chuán）。
4. 仅支持 Windows 10 x64；未做单实例限制，可同时运行多个游戏。
