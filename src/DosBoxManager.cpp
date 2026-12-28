#include "DosBoxManager.h"
#include "AppPaths.h"
#include "ConfigGenerator.h"
#include "DownloadManager.h"
#include "InstallStore.h"
#include "MetadataStore.h"
#include "Net.h"
#include "ZipUtil.h"
#include "ui/DownloadDialog.h"

#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTimer>
#include <QtConcurrent>
#include <QFutureWatcher>

DosBoxManager &DosBoxManager::instance()
{
    static DosBoxManager s;
    return s;
}

QString DosBoxManager::exePath() const
{
    return AppPaths::dosboxExe();
}

QString DosBoxManager::dosboxDir() const
{
    return QFileInfo(exePath()).absolutePath();
}

bool DosBoxManager::isInstalled() const
{
    const QFileInfo fi(exePath());
    return fi.exists() && fi.isFile() && fi.size() > 1024 * 1024;
}

bool DosBoxManager::verifyAndExtract(const QString &zipPath, QString *err)
{
    const QFileInfo fi(zipPath);
    if (!fi.exists()) {
        if (err) *err = QStringLiteral("下载的压缩包不存在");
        return false;
    }
    if (fi.size() != Urls::dosboxXSize()) {
        if (err) *err = QStringLiteral("DOSBox-X 压缩包大小不符（%1 字节，期望 %2）").arg(fi.size()).arg(Urls::dosboxXSize());
        return false;
    }
    // SHA-256 check against the pinned release archive.
    QFile f(zipPath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (err) *err = QStringLiteral("无法读取下载的压缩包");
        return false;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(&f);
    f.close();
    const QString got = QString::fromLatin1(hash.result().toHex());
    if (got.compare(Urls::dosboxXSha256(), Qt::CaseInsensitive) != 0) {
        if (err) *err = QStringLiteral("DOSBox-X 压缩包 SHA-256 校验失败");
        return false;
    }
    // Zip CRC validation.
    QString zerr;
    if (!ZipUtil::verifyArchive(zipPath, &zerr)) {
        if (err) *err = QStringLiteral("DOSBox-X 压缩包校验失败：%1").arg(zerr);
        return false;
    }
    const QString dest = AppPaths::dosboxDir();
    QDir().mkpath(dest);
    QString eerr;
    // Prefer the SDL2 build (better window scaling on Windows 10).
    int n = ZipUtil::extractSubdir(zipPath, QStringLiteral("mingw-build/mingw-sdl2/"), dest, &eerr);
    if (n < 0) {
        n = ZipUtil::extractSubdir(zipPath, QStringLiteral("mingw-build/mingw/"), dest, &eerr);
    }
    if (n < 0) {
        if (err) *err = QStringLiteral("解压 DOSBox-X 失败：%1").arg(eerr);
        return false;
    }
    const QFileInfo exe(dest + QStringLiteral("/dosbox-x.exe"));
    if (!exe.exists() || exe.size() < 1024 * 1024) {
        if (err) *err = QStringLiteral("解压后未找到 dosbox-x.exe");
        return false;
    }
    return true;
}

bool DosBoxManager::downloadAndInstall(QString *err,
                                       std::function<void(qint64, qint64)> onProgress,
                                       std::function<void(const QString &)> onStage)
{
    if (isInstalled()) return true;
    QDir().mkpath(AppPaths::tmpDir());
    const QString zipPath = AppPaths::tmpDir() + QStringLiteral("/dosbox-x-portable.zip");
    // Reuse a previously downloaded archive if it passes verification (resume after interruption).
    if (QFileInfo::exists(zipPath)) {
        if (onStage) onStage(QStringLiteral("检测到已下载的 DOSBox-X 安装包，正在校验（SHA-256 / CRC）并解压…"));
        QString verr;
        if (verifyAndExtract(zipPath, &verr)) {
            QFile::remove(zipPath);
            emit installed();
            return true;
        }
        QFile::remove(zipPath);
    }

    if (onStage) onStage(QStringLiteral("正在下载 DOSBox-X 便携版（约 44 MB）…"));
    bool ok = false;
    QString error;
    QEventLoop loop;
    DownloadJob job;
    QObject::connect(&job, &DownloadJob::progress, [&](qint64 r, qint64 t) { if (onProgress) onProgress(r, t); });
    QObject::connect(&job, &DownloadJob::finished, [&](bool success, const QString &e) {
        ok = success;
        error = e;
        loop.quit();
    });
    job.start(Urls::dosboxX(), zipPath);
    loop.exec();

    if (!ok) {
        QFile::remove(zipPath);
        if (err) *err = QStringLiteral("下载 DOSBox-X 失败：%1").arg(error);
        return false;
    }

    if (onStage) onStage(QStringLiteral("正在校验（SHA-256 / CRC）并解压 DOSBox-X…"));
    // Verify + extract in a worker thread while keeping the UI responsive.
    QString verr;
    bool vok = false;
    QEventLoop vloop;
    QFutureWatcher<bool> watcher;
    QObject::connect(&watcher, &QFutureWatcher<bool>::finished, [&]() {
        vok = watcher.result();
        vloop.quit();
    });
    watcher.setFuture(QtConcurrent::run([zipPath, &verr]() {
        return DosBoxManager::verifyAndExtract(zipPath, &verr);
    }));
    vloop.exec();
    QFile::remove(zipPath);
    if (!vok) {
        if (err) *err = verr;
        return false;
    }
    emit installed();
    return true;
}

bool DosBoxManager::ensureInstalled(QWidget *parent)
{
    if (isInstalled()) return true;
    DownloadDialog dlg(QStringLiteral("准备 DOSBox-X"),
                       QStringLiteral("程序目录下未检测到 DOSBox-X，正在下载便携版（约 44 MB）。\n下载完成后会校验 SHA-256 与压缩包 CRC，再解压到程序目录。"),
                       parent);
    dlg.setCancelVisible(false);
    QString err;
    bool ok = false;
    QTimer::singleShot(80, &dlg, [&]() {
        ok = downloadAndInstall(&err,
            [&](qint64 r, qint64 t) { dlg.setProgress(r, t); },
            [&](const QString &s) { dlg.setStatus(s); });
        dlg.allowClose(true);
        if (ok) dlg.accept();
        else dlg.setStatus(QStringLiteral("下载失败：%1").arg(err));
    });
    dlg.exec();
    if (!ok) setProperty("lastError", err);
    return ok;
}

QProcess *DosBoxManager::startDosbox(const QString &confPath, QString *err)
{
    const QString exe = exePath();
    if (!QFileInfo::exists(exe)) {
        if (err) *err = QStringLiteral("未找到 DOSBox-X：%1").arg(exe);
        return nullptr;
    }
    auto *proc = new QProcess();
    proc->setProgram(exe);
    proc->setWorkingDirectory(dosboxDir());
    const QString shortConf = AppPaths::shortPath(confPath);
    proc->setArguments({QStringLiteral("-noconsole"), QStringLiteral("-conf"), shortConf});
    proc->start();
    if (!proc->waitForStarted(8000)) {
        if (err) *err = QStringLiteral("无法启动 DOSBox-X：%1").arg(proc->errorString());
        delete proc;
        return nullptr;
    }
    return proc;
}

QProcess *DosBoxManager::launch(const QString &identifier, QString *err)
{
    const Game *g = MetadataStore::instance().find(identifier);
    if (!g) {
        if (err) *err = QStringLiteral("未找到游戏信息：%1").arg(identifier);
        return nullptr;
    }
    InstallStore &store = InstallStore::instance();
    if (!store.isInstalled(identifier)) {
        if (err) *err = QStringLiteral("游戏尚未安装：%1").arg(g->displayName());
        return nullptr;
    }
    const InstalledGame ig = store.info(identifier);
    const QString conf = ConfigGenerator::confPath(identifier);
    if (!ig.customConf || !QFileInfo::exists(conf)) {
        if (!ConfigGenerator::writeConf(*g, ig, err)) return nullptr;
        if (ig.customConf && !QFileInfo::exists(conf)) store.setCustomConf(identifier, false);
    }
    return startDosbox(conf, err);
}
