#include "DetailDialog.h"
#include "ConfEditDialog.h"
#include "GameSettingsDialog.h"
#include "Theme.h"

#include "../AppPaths.h"
#include "../ConfigGenerator.h"
#include "../CoverCache.h"
#include "../DownloadManager.h"
#include "../InstallStore.h"
#include "../MetadataStore.h"
#include "../ShortcutManager.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QLinearGradient>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

DetailDialog::DetailDialog(const Game &game, QWidget *parent)
    : QDialog(parent), m_game(game)
{
    setWindowTitle(game.displayName());
    setModal(true);
    setMinimumSize(640, 480);
    resize(680, 540);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(14);

    // Header: cover + title/chips/keymaps
    auto *head = new QHBoxLayout();
    head->setSpacing(18);
    m_cover = new QLabel(this);
    m_cover->setFixedSize(216, 162);
    m_cover->setStyleSheet(QStringLiteral("border-radius:10px; background:#1c222d;"));
    m_cover->setAlignment(Qt::AlignCenter);
    head->addWidget(m_cover, 0, Qt::AlignTop);

    auto *info = new QVBoxLayout();
    info->setSpacing(8);
    m_title = new QLabel(game.displayName(), this);
    m_title->setObjectName(QStringLiteral("gameTitle"));
    m_title->setWordWrap(true);
    info->addWidget(m_title);

    m_subtitle = new QLabel(this);
    m_subtitle->setObjectName(QStringLiteral("gameSubTitle"));
    m_subtitle->setWordWrap(true);
    QStringList sub;
    if (!game.nameEn.isEmpty() && game.nameEn != game.nameZh) sub << game.nameEn;
    if (game.nameHant != game.nameZh && !game.nameHant.isEmpty()) sub << QStringLiteral("繁体：%1").arg(game.nameHant);
    m_subtitle->setText(sub.join(QStringLiteral("   ·   ")));
    m_subtitle->setVisible(!sub.isEmpty());
    info->addWidget(m_subtitle);

    m_chips = new QLabel(this);
    m_chips->setTextFormat(Qt::RichText);
    info->addWidget(m_chips);

    m_keymaps = new QLabel(this);
    m_keymaps->setObjectName(QStringLiteral("hintLabel"));
    m_keymaps->setWordWrap(true);
    if (!game.keymaps.isEmpty()) {
        m_keymaps->setText(QStringLiteral("操作：%1").arg(game.keymaps));
    } else {
        m_keymaps->setVisible(false);
    }
    info->addWidget(m_keymaps);
    info->addStretch();
    head->addLayout(info, 1);
    root->addLayout(head);

    // Description
    m_desc = new QTextBrowser(this);
    m_desc->setOpenExternalLinks(true);
    m_desc->setMinimumHeight(140);
    if (!game.description.isEmpty()) {
        m_desc->setPlainText(game.description);
    } else {
        m_desc->setPlainText(QStringLiteral("暂无简介。"));
    }
    root->addWidget(m_desc, 1);

    // Progress box (hidden unless downloading)
    m_progressBox = new QWidget(this);
    auto *pl = new QVBoxLayout(m_progressBox);
    pl->setContentsMargins(0, 0, 0, 0);
    pl->setSpacing(8);
    m_progLabel = new QLabel(QStringLiteral("正在下载…"), m_progressBox);
    m_progLabel->setObjectName(QStringLiteral("hintLabel"));
    pl->addWidget(m_progLabel);
    m_bar = new QProgressBar(m_progressBox);
    m_bar->setFixedHeight(18);
    m_bar->setRange(0, 1000);
    pl->addWidget(m_bar);
    auto *prow = new QHBoxLayout();
    prow->addStretch();
    auto *btnCancel = new QPushButton(QStringLiteral("取消下载"), m_progressBox);
    btnCancel->setObjectName(QStringLiteral("ghostButton"));
    auto *btnBg = new QPushButton(QStringLiteral("后台运行"), m_progressBox);
    btnBg->setObjectName(QStringLiteral("ghostButton"));
    prow->addWidget(btnCancel);
    prow->addWidget(btnBg);
    pl->addLayout(prow);
    m_progressBox->setVisible(false);
    root->addWidget(m_progressBox);
    connect(btnCancel, &QPushButton::clicked, this, [this]() {
        DownloadManager::instance().cancelGame(m_game.identifier);
    });
    connect(btnBg, &QPushButton::clicked, this, [this]() {
        m_launchAfter = false;
        accept(); // download keeps running in background
    });

    // Buttons area (rebuilt in refreshState)
    m_buttonBox = new QWidget(this);
    m_buttonLayout = new QVBoxLayout(m_buttonBox);
    m_buttonLayout->setContentsMargins(0, 0, 0, 0);
    root->addWidget(m_buttonBox);

    connect(&CoverCache::instance(), &CoverCache::coverReady, this, &DetailDialog::onCoverReady);
    connect(&DownloadManager::instance(), &DownloadManager::gameProgress, this, &DetailDialog::onProgress);
    connect(&DownloadManager::instance(), &DownloadManager::gameStage, this, [this](const QString &id, const QString &stage) {
        if (id == m_game.identifier) m_progLabel->setText(stage);
    });
    connect(&DownloadManager::instance(), &DownloadManager::gameFinished, this, &DetailDialog::onFinished);

    updateCover();
    refreshState();
}

void DetailDialog::updateCover()
{
    const QSize sz = m_cover->size();
    const QImage img = CoverCache::instance().coverImage(m_game);
    if (!img.isNull()) {
        const QImage scaled = img.scaled(sz, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const QImage cropped = scaled.copy((scaled.width() - sz.width()) / 2, (scaled.height() - sz.height()) / 2, sz.width(), sz.height());
        m_cover->setPixmap(QPixmap::fromImage(cropped));
    } else {
        QPixmap ph(sz);
        ph.fill(Qt::transparent);
        QPainter p(&ph);
        const uint h = qHash(m_game.displayName());
        QLinearGradient g(0, 0, sz.width(), sz.height());
        g.setColorAt(0, QColor::fromHsv(int(h % 360), 70, 90));
        g.setColorAt(1, QColor::fromHsv(int((h / 360) % 360), 90, 45));
        p.fillRect(QRect(QPoint(0, 0), sz), g);
        QFont f = p.font();
        f.setBold(true);
        f.setPixelSize(64);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255, 190));
        p.drawText(QRect(QPoint(0, 0), sz), Qt::AlignCenter, m_game.displayName().left(1));
        p.end();
        m_cover->setPixmap(ph);
    }
}

void DetailDialog::onCoverReady(const QString &key)
{
    if (key == CoverCache::instance().keyFor(m_game)) updateCover();
}

void DetailDialog::refreshState()
{
    const bool installed = InstallStore::instance().isInstalled(m_game.identifier);
    const bool downloading = DownloadManager::instance().isDownloading(m_game.identifier);

    // Chips
    QStringList chips;
    auto chip = [](const QString &text, const QString &color) {
        return QStringLiteral("<span style='background-color:%1;color:#e6eaf2;border-radius:8px;padding:3px 9px;'>%2</span>")
            .arg(color, text.toHtmlEscaped());
    };
    if (!m_game.type.isEmpty()) chips << chip(Game::typeLabel(m_game.type), QStringLiteral("#2b3a55"));
    if (m_game.year > 0) chips << chip(QString::number(m_game.year), QStringLiteral("#2b3a55"));
    if (!m_game.sizeText().isEmpty()) chips << chip(m_game.sizeText(), QStringLiteral("#2b3a55"));
    chips << (installed ? chip(QStringLiteral("已安装"), QStringLiteral("#1b5a36"))
                        : chip(QStringLiteral("未安装"), QStringLiteral("#3a2a1a")));
    m_chips->setText(chips.join(QStringLiteral("&nbsp; ")));

    m_progressBox->setVisible(downloading);
    m_buttonBox->setVisible(!downloading);

    // Clear old buttons
    QLayoutItem *item;
    while ((item = m_buttonLayout->takeAt(0)) != nullptr) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }
    if (downloading) return;

    auto *row = new QHBoxLayout();
    row->setSpacing(8);

    if (installed) {
        auto *btnLaunch = new QPushButton(QStringLiteral("启动游戏"), m_buttonBox);
        btnLaunch->setObjectName(QStringLiteral("primaryButton"));
        btnLaunch->setMinimumWidth(110);
        connect(btnLaunch, &QPushButton::clicked, this, [this]() {
            emit launchRequested(m_game.identifier);
            accept();
        });
        row->addWidget(btnLaunch);
        btnLaunch->setDefault(true);
        btnLaunch->setFocus();

        auto *btnSettings = new QPushButton(QStringLiteral("游戏设置…"), m_buttonBox);
        connect(btnSettings, &QPushButton::clicked, this, &DetailDialog::openSettings);
        row->addWidget(btnSettings);

        auto *btnConf = new QPushButton(QStringLiteral("编辑配置…"), m_buttonBox);
        connect(btnConf, &QPushButton::clicked, this, &DetailDialog::openConfEditor);
        row->addWidget(btnConf);

        auto *btnShortcut = new QPushButton(QStringLiteral("创建快捷方式…"), m_buttonBox);
        connect(btnShortcut, &QPushButton::clicked, this, &DetailDialog::doCreateShortcut);
        row->addWidget(btnShortcut);

        auto *btnOpen = new QPushButton(QStringLiteral("打开目录"), m_buttonBox);
        connect(btnOpen, &QPushButton::clicked, this, [this]() {
            QDesktopServices::openUrl(QUrl::fromLocalFile(InstallStore::instance().gameRoot(m_game.identifier)));
        });
        row->addWidget(btnOpen);

        row->addStretch();
        auto *btnUninstall = new QPushButton(QStringLiteral("卸载"), m_buttonBox);
        btnUninstall->setObjectName(QStringLiteral("dangerButton"));
        connect(btnUninstall, &QPushButton::clicked, this, &DetailDialog::doUninstall);
        row->addWidget(btnUninstall);
    } else {
        auto *btnDownloadRun = new QPushButton(QStringLiteral("下载并启动"), m_buttonBox);
        btnDownloadRun->setObjectName(QStringLiteral("primaryButton"));
        btnDownloadRun->setMinimumWidth(110);
        connect(btnDownloadRun, &QPushButton::clicked, this, [this]() { startDownload(true); });
        row->addWidget(btnDownloadRun);
        btnDownloadRun->setDefault(true);
        btnDownloadRun->setFocus();

        auto *btnDownload = new QPushButton(QStringLiteral("仅下载"), m_buttonBox);
        connect(btnDownload, &QPushButton::clicked, this, [this]() { startDownload(false); });
        row->addWidget(btnDownload);

        auto *btnLocal = new QPushButton(QStringLiteral("导入本地 zip…"), m_buttonBox);
        btnLocal->setToolTip(QStringLiteral("已有下载好的游戏 zip 包？直接从本地导入（同样会做完整性校验）"));
        connect(btnLocal, &QPushButton::clicked, this, &DetailDialog::doImportLocalZip);
        row->addWidget(btnLocal);
        row->addStretch();
    }
    m_buttonLayout->addLayout(row);

    auto *row2 = new QHBoxLayout();
    row2->addStretch();
    auto *btnClose = new QPushButton(QStringLiteral("关闭"), m_buttonBox);
    btnClose->setObjectName(QStringLiteral("ghostButton"));
    btnClose->setMinimumWidth(84);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::reject);
    row2->addWidget(btnClose);
    m_buttonLayout->addLayout(row2);
}

void DetailDialog::startDownload(bool launchAfter)
{
    m_launchAfter = launchAfter;
    m_progLabel->setText(QStringLiteral("正在下载…"));
    m_bar->setRange(0, 0);
    m_bar->setTextVisible(false);
    DownloadManager::instance().startGame(m_game);
    refreshState();
    if (DownloadManager::instance().isDownloading(m_game.identifier)) {
        m_progressBox->setVisible(true);
        m_buttonBox->setVisible(false);
    }
}

void DetailDialog::onProgress(const QString &id, qint64 recv, qint64 total)
{
    if (id != m_game.identifier) return;
    m_progressBox->setVisible(true);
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
        m_bar->setTextVisible(false);
        m_progLabel->setText(QStringLiteral("正在下载… %1 MB").arg(recv / 1048576.0, 0, 'f', 1));
    }
}

void DetailDialog::onFinished(const QString &id, bool ok, const QString &error)
{
    if (id != m_game.identifier) return;
    if (!ok) {
        if (error == QStringLiteral("已取消下载")) {
            refreshState();
            return;
        }
        QMessageBox::warning(this, QStringLiteral("下载失败"), error);
        refreshState();
        return;
    }
    refreshState();
    emit dataChanged(m_game.identifier);
    if (m_launchAfter) {
        m_launchAfter = false;
        emit launchRequested(m_game.identifier);
        accept();
    }
}

void DetailDialog::doUninstall()
{
    const QString name = m_game.displayName();
    auto ret = QMessageBox::question(this, QStringLiteral("卸载游戏"),
        QStringLiteral("确定卸载《%1》吗？\n\n卸载前会先把存档备份到：\n%2")
            .arg(name, AppPaths::displayPath(InstallStore::instance().savesPath(m_game.identifier))));
    if (ret != QMessageBox::Yes) return;
    InstallStore &store = InstallStore::instance();
    const int saved = store.backupSaves(m_game.identifier);
    const QString dir = store.gameDir(m_game.identifier);
    QDir(dir).removeRecursively();
    QFile::remove(ConfigGenerator::confPath(m_game.identifier));
    store.removeInstalled(m_game.identifier);
    emit dataChanged(m_game.identifier);
    QMessageBox::information(this, QStringLiteral("已卸载"),
        saved > 0 ? QStringLiteral("《%1》已卸载，%2 个存档文件已备份到：\n%3").arg(name).arg(saved).arg(AppPaths::displayPath(store.savesPath(m_game.identifier)))
                  : QStringLiteral("《%1》已卸载（未检测到需要备份的存档文件）。").arg(name));
    refreshState();
}

void DetailDialog::doCreateShortcut()
{
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("选择快捷方式保存目录"),
                                                          AppPaths::shortcutsDir());
    if (dir.isEmpty()) return;
    QString err, lnk;
    if (ShortcutManager::createShortcut(m_game, dir, &err, &lnk)) {
        QMessageBox::information(this, QStringLiteral("已创建快捷方式"),
                                 QStringLiteral("快捷方式已创建：\n%1\n\n双击它会直接启动游戏，不显示启动器窗口。").arg(AppPaths::displayPath(lnk)));
    } else {
        QMessageBox::warning(this, QStringLiteral("创建失败"), err);
    }
}

QString DetailDialog::localZipFilter(const QString &gameName)
{
    // 过滤串语法里 (*) 括号、;; 与通配符 * ? [ ] 都是元字符，需从匹配模式中剔除，
    // 避免游戏名含特殊字符时破坏 QFileDialog 的过滤器解析。
    QString safe = gameName;
    for (const QChar &c : QStringLiteral("*?[]();"))
        safe.remove(c);
    const QString label = (safe == gameName) ? gameName : safe;
    return QStringLiteral("%1 (*%2*.zip);;%3")
        .arg(label, safe, QStringLiteral("全部 zip (*.zip)"));
}

void DetailDialog::doImportLocalZip()
{
    const QString name = m_game.displayName();
    const QString zip = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择《%1》的游戏 zip 包").arg(name), QString(),
        localZipFilter(name));
    if (zip.isEmpty()) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString err;
    const bool ok = DownloadManager::installLocalZip(m_game, zip, &err);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::warning(this, QStringLiteral("导入失败"), err);
        return;
    }
    emit dataChanged(m_game.identifier);
    QMessageBox::information(this, QStringLiteral("导入成功"),
                             QStringLiteral("《%1》已通过本地 zip 校验并安装。").arg(m_game.displayName()));
    refreshState();
}

void DetailDialog::openSettings()
{
    GameSettingsDialog dlg(m_game, this);
    if (dlg.exec() == QDialog::Accepted) {
        emit dataChanged(m_game.identifier);
        refreshState();
    }
}

void DetailDialog::openConfEditor()
{
    ConfEditDialog dlg(m_game, this);
    if (dlg.exec() == QDialog::Accepted) {
        emit dataChanged(m_game.identifier);
        refreshState();
    }
}
