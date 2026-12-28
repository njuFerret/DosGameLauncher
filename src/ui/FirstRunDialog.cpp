#include "FirstRunDialog.h"
#include "Theme.h"

#include "../AppPaths.h"
#include "../MetadataStore.h"
#include "../Net.h"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace MetadataFetcher {

static bool downloadOne(const QList<QUrl> &urls, const QString &dest,
                        std::function<void(qint64, qint64)> onProgress, QString *err)
{
    QFile::remove(dest);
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
    job.start(urls, dest);
    loop.exec();
    if (!ok) {
        if (err) *err = error;
        return false;
    }
    return true;
}

bool fetch(QString *err,
           std::function<void(qint64, qint64)> onProgress,
           std::function<void(const QString &)> onStage,
           bool allowMetaFailure,
           bool *metaMissing)
{
    AppPaths::ensureCoreDirs();
    const QString tmpDir = AppPaths::tmpDir();
    const QString tmpGames = tmpDir + QStringLiteral("/games.json");
    const QString tmpMeta = tmpDir + QStringLiteral("/meta.json");

    if (onStage) onStage(QStringLiteral("正在下载游戏目录 games.json（约 0.6 MB）…"));
    QString derr;
    if (!downloadOne(Urls::gamesJson(), tmpGames, onProgress, &derr)) {
        if (err) *err = QStringLiteral("下载 games.json 失败：%1").arg(derr);
        QFile::remove(tmpGames);
        return false;
    }
    QFile gf(tmpGames);
    if (!gf.open(QIODevice::ReadOnly)) {
        if (err) *err = QStringLiteral("无法读取下载的 games.json");
        return false;
    }
    const QByteArray gamesData = gf.readAll();
    gf.close();
    QString verr;
    int gcount = 0;
    if (!MetadataStore::validateGamesJson(gamesData, &verr, &gcount)) {
        if (err) *err = QStringLiteral("games.json 校验失败：%1").arg(verr);
        QFile::remove(tmpGames);
        return false;
    }

    bool metaOk = false;
    if (onStage) onStage(QStringLiteral("正在下载游戏简介与下载地址 meta.json（约 1.8 MB）…"));
    if (downloadOne(Urls::metaJson(), tmpMeta, onProgress, &derr)) {
        QFile mf(tmpMeta);
        if (mf.open(QIODevice::ReadOnly)) {
            const QByteArray metaData = mf.readAll();
            mf.close();
            QString merr;
            int mcount = 0;
            metaOk = MetadataStore::validateMetaJson(metaData, &merr, &mcount);
            if (!metaOk) derr = QStringLiteral("meta.json 校验失败：%1").arg(merr);
        }
    }
    if (!metaOk) {
        QFile::remove(tmpMeta);
        if (!allowMetaFailure) {
            if (err) *err = QStringLiteral("下载 meta.json 失败：%1").arg(derr);
            return false;
        }
        if (metaMissing) *metaMissing = true;
    }

    // Install validated files into the cache directory.
    const QString cacheGames = AppPaths::cacheDir() + QStringLiteral("/games.json");
    const QString cacheMeta = AppPaths::cacheDir() + QStringLiteral("/meta.json");
    QFile::remove(cacheGames);
    if (!QFile::rename(tmpGames, cacheGames)) {
        if (err) *err = QStringLiteral("无法写入缓存文件：%1").arg(cacheGames);
        return false;
    }
    if (metaOk) {
        QFile::remove(cacheMeta);
        if (!QFile::rename(tmpMeta, cacheMeta)) {
            if (err) *err = QStringLiteral("无法写入缓存文件：%1").arg(cacheMeta);
            return false;
        }
    }
    return true;
}

bool importLocal(const QString &gamesJsonPath, QString *err)
{
    AppPaths::ensureCoreDirs();
    QFile f(gamesJsonPath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (err) *err = QStringLiteral("无法读取：%1").arg(gamesJsonPath);
        return false;
    }
    const QByteArray data = f.readAll();
    f.close();
    QString verr;
    int count = 0;
    if (!MetadataStore::validateGamesJson(data, &verr, &count)) {
        if (err) *err = verr;
        return false;
    }
    QDir().mkpath(AppPaths::cacheDir());
    QFile out(AppPaths::cacheDir() + QStringLiteral("/games.json"));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (err) *err = QStringLiteral("无法写入缓存目录");
        return false;
    }
    out.write(data);
    out.close();

    // Optional sibling meta.json
    const QString siblingMeta = QFileInfo(gamesJsonPath).absolutePath() + QStringLiteral("/meta.json");
    if (QFileInfo::exists(siblingMeta)) {
        QFile mf(siblingMeta);
        if (mf.open(QIODevice::ReadOnly)) {
            const QByteArray md = mf.readAll();
            mf.close();
            QString merr;
            if (MetadataStore::validateMetaJson(md, &merr)) {
                QFile mo(AppPaths::cacheDir() + QStringLiteral("/meta.json"));
                if (mo.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    mo.write(md);
                    mo.close();
                }
            }
        }
    }
    return true;
}

} // namespace MetadataFetcher

FirstRunDialog::FirstRunDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("中文 DOS 游戏启动器"));
    setModal(true);
    setFixedWidth(520);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(26, 24, 26, 20);
    root->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("首次使用：下载游戏目录数据"), this);
    title->setObjectName(QStringLiteral("titleLabel"));
    root->addWidget(title);

    auto *desc = new QLabel(this);
    desc->setWordWrap(true);
    desc->setObjectName(QStringLiteral("dlgStatus"));
    desc->setText(QStringLiteral(
        "启动器需要先从网络下载游戏目录数据到缓存目录（只需一次）：\n\n"
        "  · games.json —— 1898 款游戏的名称、类型、年份、大小、启动文件等元数据（约 0.6 MB）\n"
        "  · meta.json —— 游戏简介、封面地址、下载地址（约 1.8 MB）\n\n"
        "下载后会做 JSON 结构校验，再保存到：\n%1\n\n"
        "之后每次启动都直接从该缓存导入，不再联网下载元数据；封面和游戏包在需要时才下载。")
        .arg(AppPaths::displayPath(AppPaths::cacheDir())));
    root->addWidget(desc);

    m_status = new QLabel(QStringLiteral("准备就绪，点击「开始下载」获取游戏目录。"), this);
    m_status->setObjectName(QStringLiteral("hintLabel"));
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    m_bar = new QProgressBar(this);
    m_bar->setFixedHeight(18);
    m_bar->setRange(0, 1000);
    m_bar->setValue(0);
    root->addWidget(m_bar);

    auto *row = new QHBoxLayout();
    m_btnImport = new QPushButton(QStringLiteral("从本地导入…"), this);
    m_btnImport->setObjectName(QStringLiteral("ghostButton"));
    row->addWidget(m_btnImport);
    row->addStretch();
    m_btnQuit = new QPushButton(QStringLiteral("退出"), this);
    m_btnQuit->setObjectName(QStringLiteral("ghostButton"));
    m_btnDownload = new QPushButton(QStringLiteral("开始下载"), this);
    m_btnDownload->setObjectName(QStringLiteral("primaryButton"));
    m_btnDownload->setMinimumWidth(110);
    row->addWidget(m_btnQuit);
    row->addWidget(m_btnDownload);
    root->addLayout(row);

    connect(m_btnDownload, &QPushButton::clicked, this, &FirstRunDialog::startDownload);
    connect(m_btnImport, &QPushButton::clicked, this, &FirstRunDialog::importLocal);
    connect(m_btnQuit, &QPushButton::clicked, this, &QDialog::reject);
}

bool FirstRunDialog::ensureMetadata(QWidget *parent)
{
    AppPaths::ensureCoreDirs();
    QString err;
    if (MetadataStore::instance().loadFromCache(&err)) return true;
    FirstRunDialog dlg(parent);
    if (dlg.exec() != QDialog::Accepted) return false;
    if (MetadataStore::instance().loadFromCache(&err)) return true;
    QMessageBox::warning(parent, QStringLiteral("加载失败"), err);
    return false;
}

void FirstRunDialog::startDownload()
{
    if (m_busy) return;
    m_busy = true;
    m_btnDownload->setEnabled(false);
    m_btnImport->setEnabled(false);
    m_btnQuit->setEnabled(false);
    m_bar->setRange(0, 0);
    m_bar->setTextVisible(false);

    QString err;
    bool metaMissing = false;
    const bool ok = MetadataFetcher::fetch(&err,
        [this](qint64 recv, qint64 total) {
            if (total > 0) {
                m_bar->setRange(0, 1000);
                m_bar->setTextVisible(true);
                m_bar->setValue(int(qBound<qint64>(qint64(0), recv * 1000 / total, qint64(1000))));
                m_bar->setFormat(QStringLiteral("%1 / %2 MB  (%3%)")
                                     .arg(recv / 1048576.0, 0, 'f', 1)
                                     .arg(total / 1048576.0, 0, 'f', 1)
                                     .arg(int(recv * 100.0 / total)));
            } else {
                m_bar->setRange(0, 0);
            }
        },
        [this](const QString &stage) { m_status->setText(stage); },
        true, &metaMissing);

    m_busy = false;
    if (!ok) {
        m_bar->setRange(0, 1000);
        m_bar->setValue(0);
        m_bar->setTextVisible(true);
        m_status->setText(QStringLiteral("下载失败：%1").arg(err));
        QMessageBox::warning(this, QStringLiteral("下载失败"), err + QStringLiteral("\n\n可以点击「从本地导入…」选择本地的 games.json，或稍后重试。"));
        m_btnDownload->setEnabled(true);
        m_btnImport->setEnabled(true);
        m_btnQuit->setEnabled(true);
        return;
    }
    if (metaMissing) {
        QMessageBox::information(this, QStringLiteral("部分数据缺失"),
            QStringLiteral("游戏目录已下载并通过校验，但简介/下载地址数据（meta.json）下载失败。\n"
                           "你仍可浏览全部游戏并导入本地 zip 包；稍后可在「设置 → 刷新元数据」重试。"));
    }
    accept();
}

void FirstRunDialog::importLocal()
{
    if (m_busy) return;
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择 games.json"), QString(),
                                                       QStringLiteral("JSON 文件 (*.json)"));
    if (path.isEmpty()) return;
    QString err;
    if (!MetadataFetcher::importLocal(path, &err)) {
        QMessageBox::warning(this, QStringLiteral("导入失败"), err);
        return;
    }
    accept();
}
