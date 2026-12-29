#include "SelfTest.h"
#include "AppPaths.h"
#include "ConfigGenerator.h"
#include "DosBoxManager.h"
#include "DownloadManager.h"
#include "InstallStore.h"
#include "MetadataStore.h"
#include "Net.h"
#include "ShortcutManager.h"
#include "ZipUtil.h"
#include "Theme.h"
#include "ui/DetailDialog.h"
#include "ui/FirstRunDialog.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTextStream>
#include <QTimer>
#include <QWidget>
#include <windows.h>
#include <dwmapi.h>

namespace {

QString g_log;
int g_fail = 0;

void log(const QString &line)
{
    g_log += line + QLatin1Char('\n');
}

/** @brief 记录一条自检断言结果，失败时累加 g_fail。 */
void check(bool cond, const QString &what, const QString &detail = QString())
{
    if (cond) {
        log(QStringLiteral("[ OK ] ") + what + (detail.isEmpty() ? QString() : QStringLiteral("  -> ") + detail));
    } else {
        ++g_fail;
        log(QStringLiteral("[FAIL] ") + what + (detail.isEmpty() ? QString() : QStringLiteral("  -> ") + detail));
    }
}

/** @brief 同步等待某游戏完成下载/校验/安装（嵌套事件循环 + 3 分钟超时）。 */
bool downloadGameSync(const QString &id, QString *err)
{
    const Game *g = MetadataStore::instance().find(id);
    if (!g) { if (err) *err = QStringLiteral("未找到游戏"); return false; }
    bool ok = false;
    QString error;
    QEventLoop loop;
    QMetaObject::Connection c1 = QObject::connect(&DownloadManager::instance(), &DownloadManager::gameFinished,
        [&](const QString &gid, bool success, const QString &e) {
            if (gid != id) return;
            ok = success;
            error = e;
            loop.quit();
        });
    QMetaObject::Connection c2 = QObject::connect(&DownloadManager::instance(), &DownloadManager::gameStage,
        [&](const QString &gid, const QString &stage) {
            if (gid == id) log(QStringLiteral("  stage: ") + stage);
        });
    DownloadManager::instance().startGame(*g);
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, [&]() {
        error = QStringLiteral("timeout");
        loop.quit();
    });
    timeout.start(180000);
    loop.exec();
    timeout.stop();
    QObject::disconnect(c1);
    QObject::disconnect(c2);
    if (!ok && err) *err = error;
    return ok;
}

} // namespace

int runSelfTest()
{
    QElapsedTimer timer;
    timer.start();
    log(QStringLiteral("=== DosGameLauncher self test ==="));
    log(QStringLiteral("appDir: %1").arg(AppPaths::appDir()));
    log(QStringLiteral("cacheDir: %1").arg(AppPaths::cacheDir()));
    log(QStringLiteral("gamesDir: %1").arg(AppPaths::gamesDir()));

    AppPaths::ensureCoreDirs();

    // 0) Path display helpers + dark title bar
    {
        const QString relCache = AppPaths::displayPath(AppPaths::cacheDir());
        check(relCache == QStringLiteral("cache"), QStringLiteral("程序目录内的路径显示为相对路径"), relCache);
        const QString relDbx = AppPaths::displayPath(AppPaths::dosboxExe());
        check(relDbx == QStringLiteral("dosbox\\dosbox-x.exe"), QStringLiteral("dosbox 路径相对显示"), relDbx);
        const QString outside = AppPaths::displayPath(QStringLiteral("C:/Windows"));
        check(outside.compare(QDir::toNativeSeparators(QStringLiteral("C:/Windows")), Qt::CaseInsensitive) == 0,
              QStringLiteral("程序目录外的路径显示完整路径"), outside);
        const QString resolved = AppPaths::resolveInputPath(QStringLiteral("games"));
        check(resolved.compare(QDir::cleanPath(AppPaths::appDir() + QStringLiteral("/games")), Qt::CaseInsensitive) == 0,
              QStringLiteral("相对输入按程序目录解析"), resolved);

        // Pin list persistence (settings.ini [pins])
        {
            const QStringList before = AppSettings::instance().pinnedGames();
            AppSettings::instance().setPinned(QStringLiteral("仙剑奇侠传"), true);
            const bool added = AppSettings::instance().isPinned(QStringLiteral("仙剑奇侠传"));
            AppSettings::instance().setPinned(QStringLiteral("仙剑奇侠传"), false);
            const bool removed = !AppSettings::instance().isPinned(QStringLiteral("仙剑奇侠传"));
            AppSettings::instance().setPinnedGames(before);
            AppSettings::instance().sync();
            check(added && removed, QStringLiteral("置顶记录写入/移除（settings.ini [pins]）"),
                  QStringLiteral("added=%1 removed=%2").arg(added).arg(removed));
        }

        // Local zip import name filter (game name + "全部 zip" fallback)
        {
            const QString f = DetailDialog::localZipFilter(QStringLiteral("大航海时代2"));
            const bool ok = f.contains(QStringLiteral("大航海时代2 (*大航海时代2*.zip)")) &&
                            f.contains(QStringLiteral(";;")) &&
                            f.contains(QStringLiteral("全部 zip (*.zip)"));
            const QString fSpecial = DetailDialog::localZipFilter(QStringLiteral("仙剑(奇侠)传*"));
            const bool safe = !fSpecial.contains(QStringLiteral("*(")) &&
                              fSpecial.contains(QStringLiteral("仙剑奇侠传 (*仙剑奇侠传*.zip)"));
            check(ok && safe, QStringLiteral("本地 zip 导入名称过滤（含游戏名 + 全部 zip 兜底 + 特殊字符转义）"),
                  f);
        }

        // Theme persistence + QSS + title bar switching (dark / light)
        {
            const QString themeBefore = AppSettings::instance().theme();
            AppSettings::instance().setTheme(QStringLiteral("light"));
            const bool lightPersisted = AppSettings::instance().theme() == QStringLiteral("light");
            AppSettings::instance().setTheme(QStringLiteral("dark"));
            const bool darkDefault = AppSettings::instance().theme() == QStringLiteral("dark");
            AppSettings::instance().setTheme(themeBefore);
            AppSettings::instance().sync();
            check(lightPersisted && darkDefault, QStringLiteral("主题设置写入/恢复（settings.ini [ui] theme）"),
                  QStringLiteral("light=%1 darkDefault=%2").arg(lightPersisted).arg(darkDefault));

            const QString qssDark = Theme::styleSheet(Theme::Mode::Dark);
            const QString qssLight = Theme::styleSheet(Theme::Mode::Light);
            check(qssDark != qssLight && qssDark.contains(QStringLiteral("#14171d")) &&
                  qssLight.contains(QStringLiteral("#f8f9fa")),
                  QStringLiteral("dark / light 两套 QSS 配色不同"),
                  QStringLiteral("dark=%1 light=%2").arg(qssDark.size()).arg(qssLight.size()));

            QWidget probe;
            probe.setWindowTitle(QStringLiteral("theme-title-probe"));
            probe.resize(240, 120);
            probe.show();
            QCoreApplication::processEvents();
            const HWND hwnd = reinterpret_cast<HWND>(probe.winId());
            Theme::applyDarkTitleBar(&probe, true);
            BOOL dark = FALSE;
            const HRESULT hr1 = DwmGetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
            check(SUCCEEDED(hr1) && dark, QStringLiteral("dark 主题 · 暗色标题栏生效"),
                  QStringLiteral("hr=0x%1 dark=%2").arg(quint32(hr1), 8, 16, QLatin1Char('0')).arg(int(dark)));
            Theme::applyDarkTitleBar(&probe, false);
            BOOL light = TRUE;
            const HRESULT hr2 = DwmGetWindowAttribute(hwnd, 20, &light, sizeof(light));
            check(SUCCEEDED(hr2) && !light, QStringLiteral("light 主题 · 亮色标题栏生效"),
                  QStringLiteral("hr=0x%1 light=%2").arg(quint32(hr2), 8, 16, QLatin1Char('0')).arg(int(light)));
            probe.close();

            // Restore the active theme to what settings say.
            Theme::setCurrentMode(Theme::fromName(themeBefore));
        }
    }

    // 1) Metadata download + validation + cache load
    {
        QString err;
        bool ok = MetadataFetcher::fetch(&err,
            {},
            [](const QString &s) { log(QStringLiteral("  stage: ") + s); },
            false, nullptr);
        check(ok, QStringLiteral("下载并校验元数据"), err);
        QString lerr;
        ok = MetadataStore::instance().loadFromCache(&lerr);
        check(ok, QStringLiteral("从缓存加载元数据"), lerr);
        check(MetadataStore::instance().count() >= 1800,
              QStringLiteral("游戏数量"), QString::number(MetadataStore::instance().count()));
        const Game *pal = MetadataStore::instance().find(QStringLiteral("仙剑奇侠传"));
        check(pal != nullptr, QStringLiteral("找到 仙剑奇侠传"));
        if (pal) {
            log(QStringLiteral("  name=%1 exe=%2 type=%3 year=%4 size=%5 pinyin=%6 cover=%7 bin=%8")
                    .arg(pal->nameZh, pal->executable, pal->type).arg(pal->year).arg(pal->filesize)
                    .arg(pal->pinyin, pal->coverImage, pal->binaryJsDos));
            check(pal->pinyin == QStringLiteral("xjqxc"), QStringLiteral("拼音首字母 xjqxc（仙剑奇侠传）"), pal->pinyin);
            check(pal->binaryJsDos.endsWith(QStringLiteral(".zip")), QStringLiteral("下载地址字段"));
            check(!pal->description.isEmpty(), QStringLiteral("简介字段"));
        }
        // repo order preserved?
        if (MetadataStore::instance().count() > 0) {
            check(MetadataStore::instance().games().first().identifier == QStringLiteral("仙剑奇侠传"),
                  QStringLiteral("仓库顺序保持"), MetadataStore::instance().games().first().identifier);
        }
    }

    // 2) DOSBox-X download + verification + extraction
    {
        QString err;
        bool ok = DosBoxManager::instance().downloadAndInstall(&err,
            {},
            [](const QString &s) { log(QStringLiteral("  stage: ") + s); });
        check(ok, QStringLiteral("下载/校验/解压 DOSBox-X"), err);
        check(DosBoxManager::instance().isInstalled(), QStringLiteral("DOSBox-X 可执行文件存在"),
              DosBoxManager::instance().exePath());
    }

    // 3) Game package download + verification + extraction
    const QString testGameId = QStringLiteral("吃豆人初代");
    {
        const Game *g = MetadataStore::instance().find(testGameId);
        check(g != nullptr, QStringLiteral("找到测试游戏 %1").arg(testGameId));
        if (g) {
            QString derr;
            const bool ok = downloadGameSync(testGameId, &derr);
            check(ok, QStringLiteral("下载/校验/解压游戏包"), derr);
            check(InstallStore::instance().isInstalled(testGameId), QStringLiteral("安装记录写入"));
            const InstalledGame ig = InstallStore::instance().info(testGameId);
            log(QStringLiteral("  installed: dir=%1 root=%2 exe=%3 size=%4")
                    .arg(ig.dirName, ig.rootRel, ig.executable).arg(ig.sizeBytes));
            check(QDir(InstallStore::instance().gameRoot(testGameId)).exists(), QStringLiteral("游戏目录存在"),
                  InstallStore::instance().gameRoot(testGameId));

            // 3b) Kept package under cache/zips + batch import from a zip directory
            {
                const QString kept = AppPaths::zipsDir() + QLatin1Char('/') + g->binaryJsDos;
                check(QFileInfo::exists(kept), QStringLiteral("下载的游戏 zip 保留到 cache/zips"), kept);
                const ImportZipResult imp = DownloadManager::importZipDirectory(AppPaths::zipsDir());
                check(imp.imported.contains(testGameId), QStringLiteral("从 zip 目录批量导入"),
                      QStringLiteral("imported=%1 failed=%2 unmatched=%3")
                          .arg(imp.imported.size()).arg(imp.failed.size()).arg(imp.unmatched.size()));
            }

            // 3c) Non-ASCII zip path (Chinese folder + Chinese file name) must validate and import
            {
                const QString zhDir = AppPaths::tmpDir() + QStringLiteral("/导入测试目录");
                QDir(zhDir).removeRecursively();
                QDir().mkpath(zhDir);
                const QString zhZip = zhDir + QLatin1Char('/') + g->displayName() + QStringLiteral(".zip");
                QFile::copy(AppPaths::zipsDir() + QLatin1Char('/') + g->binaryJsDos, zhZip);
                QString zerr;
                const bool zok = ZipUtil::verifyArchive(zhZip, &zerr);
                check(zok, QStringLiteral("中文路径/中文文件名 zip 校验通过"), zerr);
                const ImportZipResult impZh = DownloadManager::importZipDirectory(zhDir);
                check(impZh.imported.contains(testGameId) && impZh.failed.isEmpty(),
                      QStringLiteral("从中文目录导入中文名 zip"),
                      QStringLiteral("imported=%1 failed=%2")
                          .arg(impZh.imported.size()).arg(impZh.failed.join(QStringLiteral(";"))));
                QDir(zhDir).removeRecursively();
            }

            // 4) Config generation
            QString cerr;
            const QString conf = ConfigGenerator::buildConf(*g, ig, &cerr);
            check(!conf.isEmpty(), QStringLiteral("生成 DOSBox-X 配置"), cerr);
            check(conf.contains(QStringLiteral("mount c ")), QStringLiteral("配置包含 mount c"));
            check(conf.contains(QStringLiteral("[autoexec]")), QStringLiteral("配置包含 [autoexec]"));
            const QString exeBase = QFileInfo(ig.executable).completeBaseName();
            check(conf.contains(exeBase, Qt::CaseInsensitive), QStringLiteral("配置包含启动命令"), exeBase);
            log(QStringLiteral("---- conf ----\n") + conf + QStringLiteral("--------------"));
            check(ConfigGenerator::writeConf(*g, ig, &cerr), QStringLiteral("写入配置文件"), cerr);

            // 5) Run DOSBox-X with a mount smoke-test conf (autoexec replaced so it exits by itself)
            {
                const QString root = InstallStore::instance().gameRoot(testGameId);
                const QString testConf = AppPaths::tmpDir() + QStringLiteral("/selftest-dosbox.conf");
                QString text = conf;
                const int idx = text.indexOf(QStringLiteral("[autoexec]"));
                text = text.left(idx) + QStringLiteral("[autoexec]\nmount c \"%1\"\nc:\necho selftest-ok > st.txt\nexit\n")
                                                .arg(QDir::toNativeSeparators(root));
                QFile f(testConf);
                f.open(QIODevice::WriteOnly | QIODevice::Truncate);
                f.write(text.toUtf8());
                f.close();
                QProcess p;
                p.setProgram(DosBoxManager::instance().exePath());
                p.setWorkingDirectory(DosBoxManager::instance().dosboxDir());
                p.setArguments({QStringLiteral("-noconsole"), QStringLiteral("-conf"),
                                AppPaths::shortPath(testConf)});
                p.start();
                const bool started = p.waitForStarted(8000);
                const bool finished = started && p.waitForFinished(30000);
                const bool stOk = QFileInfo::exists(root + QStringLiteral("/st.txt"));
                QString content;
                if (stOk) {
                    QFile sf(root + QStringLiteral("/st.txt"));
                    if (sf.open(QIODevice::ReadOnly)) content = QString::fromUtf8(sf.readAll()).trimmed();
                    sf.close();
                    QFile::remove(root + QStringLiteral("/st.txt"));
                }
                check(started && finished && p.exitCode() == 0 && content.contains(QStringLiteral("selftest-ok")),
                      QStringLiteral("DOSBox-X 使用生成配置运行并退出"),
                      QStringLiteral("exit=%1 st=%2").arg(p.exitCode()).arg(content));
                QFile::remove(testConf);
            }

            // 5b) CD image game: bundle autoexec imgmount rewriting
            {
                const QString cdId = QStringLiteral("1942特种部队");
                const Game *cg = MetadataStore::instance().find(cdId);
                check(cg != nullptr, QStringLiteral("找到 CD 镜像测试游戏 1942特种部队"));
                if (cg) {
                    QString derr;
                    if (!InstallStore::instance().isInstalled(cdId)) {
                        const bool dok = downloadGameSync(cdId, &derr);
                        check(dok, QStringLiteral("下载 CD 游戏包"), derr);
                    }
                    const InstalledGame cig = InstallStore::instance().info(cdId);
                    QString ccerr;
                    const QString cconf = ConfigGenerator::buildConf(*cg, cig, &ccerr);
                    check(!cconf.isEmpty(), QStringLiteral("生成 CD 游戏配置"), ccerr);
                    check(cconf.contains(QStringLiteral("imgmount d \"")) && cconf.contains(QStringLiteral("cd.iso")),
                          QStringLiteral("imgmount 已改写为绝对路径"));
                    const int ae = cconf.indexOf(QStringLiteral("[autoexec]"));
                    log(QStringLiteral("---- CD autoexec ----\n") + cconf.mid(ae) + QStringLiteral("---------------------"));
                }
            }

            // 6) Shortcut + icon
            {
                const QString dir = AppPaths::appDir() + QStringLiteral("/selftest_shortcuts");
                QDir(dir).removeRecursively();
                QString serr, lnk;
                const bool ok2 = ShortcutManager::createShortcut(*g, dir, &serr, &lnk);
                check(ok2 && QFileInfo::exists(lnk), QStringLiteral("创建 .lnk 快捷方式"), ok2 ? lnk : serr);
                const QString ico = AppPaths::iconDir() + QLatin1Char('/') + InstallStore::asciiDirName(testGameId) + QStringLiteral(".ico");
                check(QFileInfo::exists(ico) && QFileInfo(ico).size() > 500, QStringLiteral("生成 .ico 图标"), ico);
                QDir(dir).removeRecursively();
            }

            // 7) Save backup
            {
                const QString root = InstallStore::instance().gameRoot(testGameId);
                QFile sf(root + QStringLiteral("/SAVE.DAT"));
                sf.open(QIODevice::WriteOnly);
                sf.write("save-data-12345");
                sf.close();
                const int n = InstallStore::instance().backupSaves(testGameId);
                const QString backed = InstallStore::instance().savesPath(testGameId) + QStringLiteral("/SAVE.DAT");
                check(n >= 1 && QFileInfo::exists(backed), QStringLiteral("存档备份到 saves/<游戏名>/"),
                      QStringLiteral("copied=%1 path=%2").arg(n).arg(backed));
                QFile::remove(root + QStringLiteral("/SAVE.DAT"));
                QFile::remove(backed);
            }

            // 8) Zip verification negative test: truncated/corrupted archive must be rejected
            {
                const QString badZip = AppPaths::tmpDir() + QStringLiteral("/bad.zip");
                QFile bf(badZip);
                bf.open(QIODevice::WriteOnly | QIODevice::Truncate);
                bf.write(QByteArray("PK\x03\x04 this is not a real zip archive"));
                bf.close();
                QString zerr;
                const bool bad = ZipUtil::verifyArchive(badZip, &zerr);
                check(!bad, QStringLiteral("损坏的压缩包被校验拒绝"), zerr);
                QFile::remove(badZip);
            }
        }
    }

    log(QStringLiteral("=== finished in %1 ms, failures=%2 ===").arg(timer.elapsed()).arg(g_fail));
    QFile out(AppPaths::appDir() + QStringLiteral("/selftest.log"));
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        out.write(g_log.toUtf8());
        out.close();
    }
    return g_fail == 0 ? 0 : 1;
}
