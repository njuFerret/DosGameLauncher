#include "MainWindow.h"
#include "DetailDialog.h"
#include "FirstRunDialog.h"
#include "GameCardDelegate.h"
#include "SettingsDialog.h"
#include "Theme.h"

#include "../AppPaths.h"
#include "../CoverCache.h"
#include "../DosBoxManager.h"
#include "../DownloadManager.h"
#include "../InstallStore.h"
#include "../MetadataStore.h"
#include "../ShortcutManager.h"

#include <QApplication>
#include <algorithm>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScrollBar>
#include <QStatusBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("中文 DOS 游戏启动器"));
    resize(1300, 840);
    setMinimumSize(1000, 660);
    buildUi();
    buildSidebar();

    connect(&CoverCache::instance(), &CoverCache::coverReady, this, [this](const QString &) {
        if (m_grid) m_grid->viewport()->update();
    });
    connect(&DownloadManager::instance(), &DownloadManager::gameProgress, this, &MainWindow::onDownloadProgress);
    connect(&DownloadManager::instance(), &DownloadManager::gameFinished, this, &MainWindow::onDownloadFinished);
    connect(&InstallStore::instance(), &InstallStore::changed, this, &MainWindow::onStoreChanged);
    connect(Theme::notifier(), &Theme::Notifier::changed, this, [this]() {
        if (m_grid) m_grid->viewport()->update();
    });
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    setCentralWidget(central);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(18, 14, 18, 8);
    root->setSpacing(12);

    // ---- Header ----
    auto *header = new QHBoxLayout();
    header->setSpacing(12);
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("中文 DOS 游戏"), central);
    title->setObjectName(QStringLiteral("titleLabel"));
    auto *subtitle = new QLabel(QStringLiteral("经典 DOS 游戏合集 · 点击图标即玩"), central);
    subtitle->setObjectName(QStringLiteral("subtitleLabel"));
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    header->addLayout(titleBox);
    header->addStretch();

    m_search = new QLineEdit(central);
    m_search->setObjectName(QStringLiteral("searchBox"));
    m_search->setPlaceholderText(QStringLiteral("搜索游戏名 / 拼音首字母（如 xjqxz）/ 类型…"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(320);
    header->addWidget(m_search);

    m_sort = new QComboBox(central);
    m_sort->addItems({QStringLiteral("默认排序"), QStringLiteral("按名称"), QStringLiteral("年份（新→旧）"),
                      QStringLiteral("大小（小→大）"), QStringLiteral("按类型")});
    m_sort->setFixedWidth(132);
    header->addWidget(m_sort);

    auto *btnSettings = new QPushButton(QStringLiteral("设置"), central);
    btnSettings->setObjectName(QStringLiteral("ghostButton"));
    header->addWidget(btnSettings);
    root->addLayout(header);

    // ---- Content ----
    auto *content = new QHBoxLayout();
    content->setSpacing(14);

    auto *sidePanel = new QWidget(central);
    sidePanel->setFixedWidth(204);
    auto *sideLay = new QVBoxLayout(sidePanel);
    sideLay->setContentsMargins(0, 0, 0, 0);
    sideLay->setSpacing(6);
    auto *lblStatus = new QLabel(QStringLiteral("状态"), sidePanel);
    lblStatus->setObjectName(QStringLiteral("sectionLabel"));
    sideLay->addWidget(lblStatus);
    m_statusList = new QListWidget(sidePanel);
    m_statusList->setObjectName(QStringLiteral("sidebar"));
    m_statusList->setFixedHeight(3 * 34 + 14);
    m_statusList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_statusList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sideLay->addWidget(m_statusList);
    auto *lblType = new QLabel(QStringLiteral("类型"), sidePanel);
    lblType->setObjectName(QStringLiteral("sectionLabel"));
    sideLay->addWidget(lblType);
    m_typeList = new QListWidget(sidePanel);
    m_typeList->setObjectName(QStringLiteral("sidebar"));
    sideLay->addWidget(m_typeList, 1);

    // 版权声明位于左侧栏底部（跟随类型列表下方的空白区域）
    auto *copyrightLabel = new QLabel(QStringLiteral("© 2026 ferret@NJTech 版权所有"), sidePanel);
    copyrightLabel->setObjectName(QStringLiteral("copyrightLabel"));
    copyrightLabel->setAlignment(Qt::AlignCenter | Qt::AlignVCenter);
    copyrightLabel->setWordWrap(true);
    sideLay->addWidget(copyrightLabel);
    content->addWidget(sidePanel);

    m_grid = new QListWidget(central);
    m_grid->setViewMode(QListView::IconMode);
    m_grid->setFlow(QListView::LeftToRight);
    m_grid->setWrapping(true);
    m_grid->setResizeMode(QListView::Adjust);
    m_grid->setMovement(QListView::Static);
    m_grid->setUniformItemSizes(true);
    m_grid->setSpacing(4);
    m_grid->setGridSize(QSize(GameCardDelegate::kItemW, GameCardDelegate::kItemH));
    m_grid->setSelectionMode(QAbstractItemView::SingleSelection);
    m_grid->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_grid->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_grid->setMouseTracking(true);
    m_grid->setItemDelegate(new GameCardDelegate(m_grid));
    m_grid->setContextMenuPolicy(Qt::CustomContextMenu);
    m_grid->setFrameShape(QFrame::NoFrame);
    m_grid->viewport()->setAutoFillBackground(false);
    content->addWidget(m_grid, 1);
    root->addLayout(content, 1);

    // ---- Status bar ----
    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->setSizeGripEnabled(true);

    // ---- Signals ----
    auto *searchTimer = new QTimer(this);
    searchTimer->setSingleShot(true);
    searchTimer->setInterval(160);
    connect(m_search, &QLineEdit::textChanged, this, [searchTimer](const QString &) { searchTimer->start(); });
    connect(searchTimer, &QTimer::timeout, this, &MainWindow::rebuildList);
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this](int) { rebuildList(); });
    connect(m_statusList, &QListWidget::currentRowChanged, this, &MainWindow::onSidebarChanged);
    connect(m_typeList, &QListWidget::currentRowChanged, this, &MainWindow::onSidebarChanged);
    connect(m_grid, &QListWidget::itemClicked, this, &MainWindow::onItemClicked);
    connect(m_grid, &QListWidget::customContextMenuRequested, this, &MainWindow::onContextMenu);
    connect(btnSettings, &QPushButton::clicked, this, &MainWindow::openSettings);
}

void MainWindow::buildSidebar()
{
    m_statusList->clear();
    auto addStatus = [this](const QString &text, int val) {
        auto *it = new QListWidgetItem(text, m_statusList);
        it->setData(Qt::UserRole, val);
    };
    addStatus(QStringLiteral("全部"), 0);
    addStatus(QStringLiteral("已安装"), 1);
    addStatus(QStringLiteral("未安装"), 2);
    m_statusList->setCurrentRow(0);

    m_typeList->clear();
    auto *allIt = new QListWidgetItem(QStringLiteral("全部类型"), m_typeList);
    allIt->setData(Qt::UserRole, QString());
    const QStringList types = {QStringLiteral("ACT"), QStringLiteral("RPG"), QStringLiteral("SLG"), QStringLiteral("SIM"),
                               QStringLiteral("AVG"), QStringLiteral("PUZ"), QStringLiteral("SPG"), QStringLiteral("RTS"),
                               QStringLiteral("HGA")};
    QHash<QString, int> counts;
    for (const Game &g : MetadataStore::instance().games()) counts[g.type]++;
    for (const QString &t : types) {
        if (!counts.contains(t)) continue;
        auto *it = new QListWidgetItem(QStringLiteral("%1  %2").arg(Game::typeLabel(t)).arg(counts.value(t)), m_typeList);
        it->setData(Qt::UserRole, t);
        it->setToolTip(t);
    }
    m_typeList->setCurrentRow(0);
    updateCounts();
}

void MainWindow::updateCounts()
{
    const int total = MetadataStore::instance().count();
    const int inst = InstallStore::instance().installedCount();
    if (m_statusList && m_statusList->count() == 3) {
        m_statusList->item(0)->setText(QStringLiteral("全部  (%1)").arg(total));
        m_statusList->item(1)->setText(QStringLiteral("已安装  (%1)").arg(inst));
        m_statusList->item(2)->setText(QStringLiteral("未安装  (%1)").arg(qMax(0, total - inst)));
    }
    updateStatusBar();
}

void MainWindow::updateStatusBar()
{
    if (!m_statusLabel) return;
    const int total = MetadataStore::instance().count();
    const int inst = InstallStore::instance().installedCount();
    const int shown = m_visible.size();
    QString txt = QStringLiteral("共 %1 款 · 已安装 %2 款").arg(total).arg(inst);
    if (shown != total) txt += QStringLiteral(" · 当前筛选 %1 款").arg(shown);
    txt += QStringLiteral("   |   游戏目录：%1").arg(AppPaths::displayPath(AppPaths::gamesDir()));
    if (!DosBoxManager::instance().isInstalled())
        txt += QStringLiteral("   |   DOSBox-X 未下载（首次启动游戏时自动下载）");
    m_statusLabel->setText(txt);
}

bool MainWindow::initialize()
{
    if (!FirstRunDialog::ensureMetadata(this)) return false;
    InstallStore::instance().load();
    AppPaths::ensureCoreDirs();
    buildSidebar();
    rebuildList();
    updateStatusBar();
    return true;
}

bool MainWindow::matchesQuery(const Game &g, const QStringList &terms) const
{
    const QString zh = g.nameZh.toLower();
    const QString hant = g.nameHant.toLower();
    const QString en = g.nameEn.toLower();
    const QString id = g.identifier.toLower();
    const QString py = g.pinyin.toLower();
    const QString type = g.type.toLower();
    const QString typeL = Game::typeLabel(g.type).toLower();
    for (const QString &t : terms) {
        if (t.isEmpty()) continue;
        if (!zh.contains(t) && !hant.contains(t) && !en.contains(t) && !id.contains(t)
            && !py.contains(t) && !type.contains(t) && !typeL.contains(t)) {
            return false;
        }
    }
    return true;
}

void MainWindow::onSidebarChanged()
{
    if (m_rebuilding) return;
    if (auto *it = m_statusList->currentItem()) m_statusFilter = it->data(Qt::UserRole).toInt();
    if (auto *it = m_typeList->currentItem()) m_typeFilter = it->data(Qt::UserRole).toString();
    rebuildList();
}

void MainWindow::rebuildList()
{
    if (m_rebuilding) return;
    m_rebuilding = true;
    QApplication::setOverrideCursor(Qt::WaitCursor);

    const auto &games = MetadataStore::instance().games();
    const QString query = m_search->text().trimmed().toLower();
    const QStringList terms = query.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    InstallStore &store = InstallStore::instance();

    QVector<int> idxs;
    idxs.reserve(games.size());
    for (int i = 0; i < games.size(); ++i) {
        const Game &g = games.at(i);
        const bool installed = store.isInstalled(g.identifier);
        if (m_statusFilter == 1 && !installed) continue;
        if (m_statusFilter == 2 && installed) continue;
        if (!m_typeFilter.isEmpty() && g.type != m_typeFilter) continue;
        if (!terms.isEmpty() && !matchesQuery(g, terms)) continue;
        idxs.append(i);
    }

    const int sortMode = m_sort ? m_sort->currentIndex() : 0;
    // Grouping: pinned games first, then installed games (both keep repository order),
    // then the remaining games ordered by the selected sort mode.
    const QStringList pins = AppSettings::instance().pinnedGames();
    auto groupOf = [&](int gameIndex) {
        const Game &g = games.at(gameIndex);
        if (pins.contains(g.identifier)) return 0;
        if (store.isInstalled(g.identifier)) return 1;
        return 2;
    };
    auto compareByMode = [&](int a, int b) -> bool {
        const Game &ga = games.at(a);
        const Game &gb = games.at(b);
        switch (sortMode) {
        case 1: {
            const int c = QString::localeAwareCompare(ga.displayName(), gb.displayName());
            return c != 0 ? c < 0 : a < b;
        }
        case 2:
            if (ga.year != gb.year) return ga.year > gb.year;
            return a < b;
        case 3:
            if (ga.filesize != gb.filesize) return ga.filesize < gb.filesize;
            return a < b;
        case 4:
            if (ga.type != gb.type) return ga.type < gb.type;
            return a < b;
        default: return a < b;
        }
    };
    std::sort(idxs.begin(), idxs.end(), [&](int a, int b) {
        const int groupA = groupOf(a);
        const int groupB = groupOf(b);
        if (groupA != groupB) return groupA < groupB;
        if (groupA <= 1) return a < b; // pinned / installed: keep repository order
        return compareByMode(a, b);
    });
    m_visible = idxs;

    const int oldScroll = m_grid->verticalScrollBar() ? m_grid->verticalScrollBar()->value() : 0;
    m_grid->setUpdatesEnabled(false);
    m_grid->clear();
    for (int gi : idxs) {
        const Game &g = games.at(gi);
        auto *item = new QListWidgetItem(m_grid);
        item->setData(Qt::UserRole, gi);
        QString tip = QStringLiteral("%1\n%2").arg(g.displayName(), g.nameEn);
        QStringList meta;
        if (!g.type.isEmpty()) meta << Game::typeLabel(g.type);
        if (g.year > 0) meta << QString::number(g.year);
        if (!g.sizeText().isEmpty()) meta << g.sizeText();
        meta << (store.isInstalled(g.identifier) ? QStringLiteral("已安装") : QStringLiteral("未安装（点击查看并下载）"));
        if (pins.contains(g.identifier)) meta << QStringLiteral("已置顶");
        tip += QStringLiteral("\n") + meta.join(QStringLiteral(" · "));
        item->setToolTip(tip);
    }
    m_grid->setUpdatesEnabled(true);
    if (m_grid->verticalScrollBar()) m_grid->verticalScrollBar()->setValue(oldScroll);
    QTimer::singleShot(0, this, [this, oldScroll]() {
        if (m_grid && m_grid->verticalScrollBar()) m_grid->verticalScrollBar()->setValue(oldScroll);
    });
    m_grid->viewport()->update();
    QApplication::restoreOverrideCursor();
    m_rebuilding = false;
    updateStatusBar();
}

void MainWindow::onItemClicked(QListWidgetItem *item)
{
    if (!item) return;
    const int gi = item->data(Qt::UserRole).toInt();
    const auto &games = MetadataStore::instance().games();
    if (gi < 0 || gi >= games.size()) return;
    const Game &g = games.at(gi);
    if (InstallStore::instance().isInstalled(g.identifier)) {
        launchGame(g.identifier);
    } else {
        openDetail(gi);
    }
}

void MainWindow::openDetail(int gameIndex)
{
    const auto &games = MetadataStore::instance().games();
    if (gameIndex < 0 || gameIndex >= games.size()) return;
    const Game &g = games.at(gameIndex);
    DetailDialog dlg(g, this);
    connect(&dlg, &DetailDialog::launchRequested, this, [this](const QString &id) {
        QTimer::singleShot(0, this, [this, id]() { launchGame(id); });
    });
    connect(&dlg, &DetailDialog::dataChanged, this, [this](const QString &) {
        updateCounts();
        m_grid->viewport()->update();
    });
    dlg.exec();
    updateCounts();
    m_grid->viewport()->update();
}

void MainWindow::onContextMenu(const QPoint &pos)
{
    QListWidgetItem *item = m_grid->itemAt(pos);
    if (!item) return;
    const int gi = item->data(Qt::UserRole).toInt();
    const auto &games = MetadataStore::instance().games();
    if (gi < 0 || gi >= games.size()) return;
    const Game g = games.at(gi);
    const bool installed = InstallStore::instance().isInstalled(g.identifier);

    QMenu menu(this);
    const bool pinned = AppSettings::instance().isPinned(g.identifier);
    menu.addAction(pinned ? QStringLiteral("取消置顶") : QStringLiteral("置顶"), this,
                   [this, id = g.identifier, pinned]() {
                       AppSettings::instance().setPinned(id, !pinned);
                       rebuildList();
                       if (m_grid) m_grid->viewport()->update();
                   });
    menu.addSeparator();
    if (installed) {
        menu.addAction(QStringLiteral("启动游戏"), this, [this, id = g.identifier]() { launchGame(id); });
        menu.addAction(QStringLiteral("查看详情"), this, [this, gi]() { openDetail(gi); });
        menu.addSeparator();
        menu.addAction(QStringLiteral("游戏设置…"), this, [this, g]() {
            DetailDialog dlg(g, this);
            dlg.exec();
            updateCounts();
            m_grid->viewport()->update();
        });
        menu.addAction(QStringLiteral("打开游戏目录"), this, [id = g.identifier]() {
            QDesktopServices::openUrl(QUrl::fromLocalFile(InstallStore::instance().gameRoot(id)));
        });
        menu.addAction(QStringLiteral("创建快捷方式…"), this, [this, g]() {
            const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("选择快捷方式保存目录"), AppPaths::shortcutsDir());
            if (dir.isEmpty()) return;
            QString err, lnk;
            if (ShortcutManager::createShortcut(g, dir, &err, &lnk)) {
                statusBar()->showMessage(QStringLiteral("快捷方式已创建：%1").arg(AppPaths::displayPath(lnk)), 5000);
            } else {
                QMessageBox::warning(this, QStringLiteral("创建失败"), err);
            }
        });
        menu.addSeparator();
        menu.addAction(QStringLiteral("卸载"), this, [this, gi]() { openDetail(gi); });
    } else {
        menu.addAction(QStringLiteral("查看详情 / 下载"), this, [this, gi]() { openDetail(gi); });
    }
    menu.exec(m_grid->viewport()->mapToGlobal(pos));
}

void MainWindow::openSettings()
{
    SettingsDialog dlg(this);
    connect(&dlg, &SettingsDialog::metadataRefreshed, this, [this]() {
        buildSidebar();
        rebuildList();
    });
    if (dlg.exec() == QDialog::Accepted) {
        // Paths may have changed: reload metadata & installed games from the new locations.
        QString err;
        MetadataStore::instance().loadFromCache(&err);
        InstallStore::instance().load();
        buildSidebar();
        rebuildList();
        updateCounts();
    }
}

void MainWindow::launchGame(const QString &identifier)
{
    const Game *g = MetadataStore::instance().find(identifier);
    if (!g) return;
    if (!InstallStore::instance().isInstalled(identifier)) {
        QMessageBox::information(this, QStringLiteral("尚未安装"),
                                 QStringLiteral("《%1》还没有安装，点击它的图标可以先下载再启动。").arg(g->displayName()));
        return;
    }
    DosBoxManager &dbx = DosBoxManager::instance();
    if (!dbx.isInstalled()) {
        if (!dbx.ensureInstalled(this)) {
            QMessageBox::warning(this, QStringLiteral("DOSBox-X 准备失败"),
                                 dbx.property("lastError").toString().isEmpty()
                                     ? QStringLiteral("无法下载 DOSBox-X，请在设置中手动指定 dosbox-x.exe 路径。")
                                     : dbx.property("lastError").toString());
            return;
        }
    }
    QString err;
    QProcess *proc = dbx.launch(identifier, &err);
    if (!proc) {
        QMessageBox::warning(this, QStringLiteral("启动失败"), err);
        return;
    }
    const bool hideLauncher = isVisible();
    if (hideLauncher) hide();
    statusBar()->showMessage(QStringLiteral("正在运行《%1》…").arg(g->displayName()));

    connect(proc, &QProcess::finished, this, [this, proc, identifier, hideLauncher](int, QProcess::ExitStatus) {
        const int saved = InstallStore::instance().backupSaves(identifier);
        proc->deleteLater();
        if (hideLauncher) {
            showNormal();
            raise();
            activateWindow();
        }
        if (saved > 0) {
            statusBar()->showMessage(QStringLiteral("游戏已退出，已备份 %1 个存档文件到 %2")
                                         .arg(saved).arg(AppPaths::displayPath(InstallStore::instance().savesPath(identifier))), 8000);
        } else {
            statusBar()->showMessage(QStringLiteral("游戏已退出"), 4000);
        }
        m_grid->viewport()->update();
    });
}

void MainWindow::onDownloadProgress(const QString &id, qint64 recv, qint64 total)
{
    Q_UNUSED(id);
    Q_UNUSED(recv);
    Q_UNUSED(total);
    if (m_grid) m_grid->viewport()->update();
}

void MainWindow::onDownloadFinished(const QString &id, bool ok, const QString &error)
{
    if (!ok && error != QStringLiteral("已取消下载")) {
        statusBar()->showMessage(QStringLiteral("下载失败：%1").arg(error), 8000);
    }
    updateCounts();
    if (m_grid) m_grid->viewport()->update();
}

void MainWindow::onStoreChanged()
{
    updateCounts();
    // Installed games are ordered ahead of the rest, so a new install/uninstall changes the order.
    rebuildList();
    if (m_grid) m_grid->viewport()->update();
}
