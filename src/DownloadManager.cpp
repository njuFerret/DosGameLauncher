#include "DownloadManager.h"
#include "AppPaths.h"
#include "InstallStore.h"
#include "MetadataStore.h"
#include "Net.h"
#include "ZipUtil.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QSet>
#include <QtConcurrent>
#include <QDateTime>
#include <QDebug>

DownloadManager &DownloadManager::instance()
{
    static DownloadManager s;
    return s;
}

bool DownloadManager::isDownloading(const QString &identifier) const
{
    return m_tasks.contains(identifier);
}

qint64 DownloadManager::received(const QString &identifier) const
{
    return m_tasks.value(identifier).recv;
}

qint64 DownloadManager::total(const QString &identifier) const
{
    return m_tasks.value(identifier).total;
}

QString DownloadManager::stage(const QString &identifier) const
{
    return m_tasks.value(identifier).stage;
}

QString DownloadManager::findExecutable(const QString &root, const QString &exeName, QString *rootRelOut)
{
    const QDir rootDir(root);
    auto findIn = [&](const QString &base, const QString &name) -> QString {
        const QString exact = base + QLatin1Char('/') + name;
        if (QFileInfo::exists(exact) && QFileInfo(exact).isFile()) return exact;
        const QDir d(base);
        for (const QString &f : d.entryList(QDir::Files | QDir::Hidden)) {
            if (f.compare(name, Qt::CaseInsensitive) == 0) return base + QLatin1Char('/') + f;
        }
        return QString();
    };

    if (!exeName.isEmpty()) {
        QString hit = findIn(root, exeName);
        if (!hit.isEmpty()) { if (rootRelOut) *rootRelOut = QStringLiteral("."); return QFileInfo(hit).fileName(); }
        // Try with common DOS extensions appended (games.json sometimes omits them).
        for (const QString &ext : {QStringLiteral(".EXE"), QStringLiteral(".COM"), QStringLiteral(".BAT")}) {
            hit = findIn(root, exeName + ext);
            if (!hit.isEmpty()) { if (rootRelOut) *rootRelOut = QStringLiteral("."); return QFileInfo(hit).fileName(); }
        }
        // Search sub directories (depth first).
        QDirIterator it(root, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString sub = it.next();
            hit = findIn(sub, exeName);
            if (hit.isEmpty()) {
                for (const QString &ext : {QStringLiteral(".EXE"), QStringLiteral(".COM"), QStringLiteral(".BAT")}) {
                    hit = findIn(sub, exeName + ext);
                    if (!hit.isEmpty()) break;
                }
            }
            if (!hit.isEmpty()) {
                if (rootRelOut) *rootRelOut = rootDir.relativeFilePath(sub);
                return QFileInfo(hit).fileName();
            }
        }
    }
    // Fallback: any executable at the root, then recursively (skip .jsdos).
    const QStringList filters = {QStringLiteral("*.exe"), QStringLiteral("*.EXE"), QStringLiteral("*.bat"),
                                 QStringLiteral("*.BAT"), QStringLiteral("*.com"), QStringLiteral("*.COM")};
    QStringList rootCands = rootDir.entryList(filters, QDir::Files);
    // Prefer names that look like launchers.
    for (const QString &pref : {QStringLiteral("PLAY"), QStringLiteral("START"), QStringLiteral("RUNME"),
                                QStringLiteral("GAME"), QStringLiteral("MAIN")}) {
        for (const QString &c : rootCands) {
            if (QFileInfo(c).completeBaseName().compare(pref, Qt::CaseInsensitive) == 0) {
                if (rootRelOut) *rootRelOut = QStringLiteral(".");
                return c;
            }
        }
    }
    if (!rootCands.isEmpty()) {
        if (rootRelOut) *rootRelOut = QStringLiteral(".");
        return rootCands.first();
    }
    QDirIterator it(root, filters, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString p = it.next();
        const QString rel = rootDir.relativeFilePath(p);
        if (rel.startsWith(QStringLiteral(".jsdos/"), Qt::CaseInsensitive)) continue;
        if (rootRelOut) *rootRelOut = QFileInfo(p).absolutePath().mid(root.length() + 1);
        return QFileInfo(p).fileName();
    }
    return QString();
}

ExtractResult DownloadManager::extractAndPrepare(const Game &g, const QString &zipPath)
{
    ExtractResult r;
    QString err;
    // 1) Full archive validation (structure + CRC32 of every entry).
    if (!ZipUtil::verifyArchive(zipPath, &err)) {
        r.error = QStringLiteral("压缩包校验失败：%1").arg(err);
        return r;
    }
    const QString dirName = InstallStore::asciiDirName(g.identifier);
    const QString dest = AppPaths::gamesDir() + QLatin1Char('/') + dirName;
    // 2) Clean reinstall: remove previous directory.
    if (QDir(dest).exists()) QDir(dest).removeRecursively();
    QDir().mkpath(dest);
    // 3) Extract (miniz verifies CRC again for each extracted entry).
    const int n = ZipUtil::extractAll(zipPath, dest, &err);
    if (n < 0) {
        QDir(dest).removeRecursively();
        r.error = QStringLiteral("解压失败：%1").arg(err);
        return r;
    }
    // 4) Locate the executable (case-insensitive, possibly in a sub directory).
    QString rootRel = QStringLiteral(".");
    QString exe = findExecutable(dest, g.executable, &rootRel);
    if (exe.isEmpty()) {
        QDir(dest).removeRecursively();
        r.error = QStringLiteral("压缩包内未找到可执行文件（%1）").arg(g.executable);
        return r;
    }
    // 5) Compute installed size.
    qint64 total = 0;
    QDirIterator it(dest, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) { it.next(); total += it.fileInfo().size(); }

    r.ok = true;
    r.dirName = dirName;
    r.rootRel = rootRel;
    r.executable = exe;
    r.size = total;
    return r;
}

static void commitInstall(const Game &g, const ExtractResult &r)
{
    InstalledGame ig;
    ig.identifier = g.identifier;
    ig.dirName = r.dirName;
    ig.rootRel = r.rootRel;
    ig.executable = r.executable;
    ig.sizeBytes = r.size;
    ig.installedAt = QDateTime::currentMSecsSinceEpoch();
    ig.customConf = false;
    InstallStore::instance().markInstalled(ig);
    InstallStore::instance().recordManifest(g.identifier);
}

// After a successful install: keep the downloaded package under <cache>/zips/<downloaded name>
// when the "keep game zips" option is enabled (default), otherwise delete the temp file.
static void finishTempZip(const QString &tmpZip)
{
    if (!AppSettings::instance().keepGameZips()) {
        QFile::remove(tmpZip);
        return;
    }
    const QString zipsDir = AppPaths::zipsDir();
    QDir().mkpath(zipsDir);
    const QString dest = zipsDir + QLatin1Char('/') + QFileInfo(tmpZip).fileName();
    QFile::remove(dest);
    if (QFile::rename(tmpZip, dest)) return;
    // Fall back to copy across volumes; keep the original only if the copy failed.
    if (QFile::copy(tmpZip, dest)) QFile::remove(tmpZip);
}

bool DownloadManager::installLocalZip(const Game &g, const QString &zipPath, QString *err)
{
    const ExtractResult r = extractAndPrepare(g, zipPath);
    if (!r.ok) {
        if (err) *err = r.error;
        return false;
    }
    commitInstall(g, r);
    return true;
}

ImportZipResult DownloadManager::importZipDirectory(
    const QString &dir,
    const std::function<bool(const QString &, int, int)> &onProgress)
{
    ImportZipResult r;
    const QDir d(dir);
    const QStringList files = d.entryList({QStringLiteral("*.zip")}, QDir::Files, QDir::Name);
    if (files.isEmpty()) return r;

    QHash<QString, const Game *> byBinary;
    QHash<QString, const Game *> byIdentifier;
    for (const Game &g : MetadataStore::instance().games()) {
        if (!g.binaryJsDos.isEmpty())
            byBinary.insert(g.binaryJsDos.toLower(), &g);
        byIdentifier.insert((g.identifier + QStringLiteral(".zip")).toLower(), &g);
    }

    QSet<QString> seen;
    const int total = files.size();
    for (int i = 0; i < total; ++i) {
        const QString name = files.at(i);
        if (onProgress && !onProgress(name, i + 1, total)) {
            r.cancelled = true;
            break;
        }
        const QString low = name.toLower();
        const Game *g = byBinary.value(low, nullptr);
        if (!g) g = byIdentifier.value(low, nullptr);
        if (!g) {
            r.unmatched.append(name);
            continue;
        }
        if (seen.contains(g->identifier)) {
            r.duplicates.append(name);
            continue;
        }
        seen.insert(g->identifier);
        QString err;
        if (installLocalZip(*g, d.filePath(name), &err)) {
            r.imported.append(g->identifier);
        } else {
            r.failed.append(QStringLiteral("%1：%2").arg(name, err));
        }
    }
    return r;
}

void DownloadManager::startGame(const Game &g)
{
    if (m_tasks.contains(g.identifier)) return;
    if (g.binaryJsDos.isEmpty()) {
        emit gameFinished(g.identifier, false, QStringLiteral("该游戏缺少下载信息（meta.json 中无对应条目），请手动导入 zip 包。"));
        return;
    }
    Task t;
    t.game = g;
    t.stage = QStringLiteral("正在下载…");
    t.job = new DownloadJob(this);
    m_tasks.insert(g.identifier, t);
    emit gameStarted(g.identifier);

    const QString tmpZip = AppPaths::tmpDir() + QLatin1Char('/') + g.binaryJsDos;
    const QString id = g.identifier;

    connect(t.job, &DownloadJob::progress, this, [this, id](qint64 recv, qint64 total) {
        auto it = m_tasks.find(id);
        if (it == m_tasks.end()) return;
        it->recv = recv;
        it->total = total;
        emit gameProgress(id, recv, total);
    });
    connect(t.job, &DownloadJob::finished, this, [this, id, tmpZip](bool ok, const QString &error) {
        auto it = m_tasks.find(id);
        if (it == m_tasks.end()) return;
        if (!ok) {
            DownloadJob *job = it->job;
            Game g2 = it->game;
            m_tasks.erase(it);
            if (job) job->deleteLater();
            emit gameFinished(id, false, QStringLiteral("下载失败：%1").arg(error));
            return;
        }
        it->stage = QStringLiteral("正在校验并解压…");
        it->job->deleteLater();
        it->job = nullptr;
        emit gameStage(id, it->stage);
        const Game g2 = it->game;

        auto *watcher = new QFutureWatcher<ExtractResult>(this);
        connect(watcher, &QFutureWatcher<ExtractResult>::finished, this, [this, watcher, id, g2, tmpZip]() {
            const ExtractResult r = watcher->result();
            watcher->deleteLater();
            if (!r.ok) {
                m_tasks.remove(id);
                QFile::remove(tmpZip);
                emit gameFinished(id, false, r.error);
                return;
            }
            commitInstall(g2, r);
            m_tasks.remove(id);
            finishTempZip(tmpZip);
            emit gameFinished(id, true, QString());
        });
        watcher->setFuture(QtConcurrent::run([g2, tmpZip]() {
            return DownloadManager::extractAndPrepare(g2, tmpZip);
        }));
    });

    t.job->start(Urls::gameZip(g.binaryJsDos), tmpZip);
}

void DownloadManager::cancelGame(const QString &identifier)
{
    auto it = m_tasks.find(identifier);
    if (it == m_tasks.end()) return;
    DownloadJob *job = it->job;
    m_tasks.erase(it);
    if (job) {
        job->disconnect(this);
        job->abort();
        job->deleteLater();
    }
    emit gameFinished(identifier, false, QStringLiteral("已取消下载"));
}
