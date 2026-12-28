#include "SettingsDialog.h"
#include "FirstRunDialog.h"
#include "DownloadDialog.h"
#include "Theme.h"

#include "../AppPaths.h"
#include "../DosBoxManager.h"
#include "../DownloadManager.h"
#include "../InstallStore.h"
#include "../MetadataStore.h"
#include "../ShortcutManager.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <functional>
#include <QUrl>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("设置"));
    setModal(true);
    setMinimumWidth(760);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(12);

    // ---- Appearance group ----
    auto *themeGroup = new QGroupBox(QStringLiteral("外观"), this);
    auto *tf = new QFormLayout(themeGroup);
    tf->setSpacing(10);
    tf->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_themeCombo = new QComboBox(themeGroup);
    m_themeCombo->addItem(QStringLiteral("dark（深色）"), QStringLiteral("dark"));
    m_themeCombo->addItem(QStringLiteral("light（浅色）"), QStringLiteral("light"));
    m_initialThemeIndex = Theme::currentMode() == Theme::Mode::Light ? 1 : 0;
    m_themeCombo->setCurrentIndex(m_initialThemeIndex);
    tf->addRow(QStringLiteral("界面主题"), m_themeCombo);
    auto *themeHint = new QLabel(QStringLiteral("切换后立即预览，点击「保存」生效；「取消」恢复原主题"), themeGroup);
    themeHint->setObjectName(QStringLiteral("hintLabel"));
    tf->addRow(QString(), themeHint);
    connect(m_themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        // Live preview only; persistence happens on Save, rollback on Cancel.
        const Theme::Mode mode = Theme::fromName(m_themeCombo->currentData().toString());
        Theme::applyToApplication(qApp, mode);
    });
    root->addWidget(themeGroup);

    // ---- Paths group ----
    auto *pathGroup = new QGroupBox(QStringLiteral("目录与组件"), this);
    auto *pf = new QFormLayout(pathGroup);
    pf->setSpacing(10);
    pf->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto addPathRow = [&](const QString &label, QLineEdit *&edit, const QString &placeholder,
                          std::function<void()> browse) {
        edit = new QLineEdit(pathGroup);
        edit->setPlaceholderText(placeholder);
        auto *btn = new QPushButton(QStringLiteral("浏览…"), pathGroup);
        btn->setFixedWidth(70);
        auto *row = new QHBoxLayout();
        row->setSpacing(6);
        row->addWidget(edit, 1);
        row->addWidget(btn);
        QObject::connect(btn, &QPushButton::clicked, this, [browse]() { browse(); });
        pf->addRow(label, row);
    };
    addPathRow(QStringLiteral("游戏目录"), m_gamesDir, QStringLiteral("默认：games（相对程序目录）"),
               [this]() { browseGamesDir(); });
    addPathRow(QStringLiteral("缓存目录"), m_cacheDir, QStringLiteral("默认：cache（相对程序目录）"),
               [this]() { browseCacheDir(); });
    addPathRow(QStringLiteral("快捷方式目录"), m_shortcutsDir, QStringLiteral("默认：桌面"),
               [this]() { browseShortcutsDir(); });
    addPathRow(QStringLiteral("DOSBox-X 路径"), m_dosboxPath, QStringLiteral("默认：dosbox\\dosbox-x.exe（相对程序目录）"),
               [this]() { browseDosboxExe(); });

    {
        auto *row = new QHBoxLayout();
        m_dosboxStatus = new QLabel(pathGroup);
        m_dosboxStatus->setObjectName(QStringLiteral("hintLabel"));
        auto *btnDl = new QPushButton(QStringLiteral("下载 DOSBox-X"), pathGroup);
        btnDl->setObjectName(QStringLiteral("ghostButton"));
        row->addWidget(m_dosboxStatus, 1);
        row->addWidget(btnDl);
        QObject::connect(btnDl, &QPushButton::clicked, this, &SettingsDialog::downloadDosbox);
        pf->addRow(QStringLiteral(""), row);
    }
    root->addWidget(pathGroup);

    // ---- Download & import group ----
    auto *dlGroup = new QGroupBox(QStringLiteral("下载与导入"), this);
    auto *dlLay = new QVBoxLayout(dlGroup);
    dlLay->setSpacing(8);
    m_keepZips = new QCheckBox(QStringLiteral("保留下载的游戏压缩包（安装后移动到 zips 目录，便于离线备份或迁移）"), dlGroup);
    dlLay->addWidget(m_keepZips);
    {
        auto *row = new QHBoxLayout();
        auto *hint = new QLabel(QStringLiteral("zips 目录：%1").arg(AppPaths::displayPath(AppPaths::zipsDir())), dlGroup);
        hint->setObjectName(QStringLiteral("hintLabel"));
        auto *btnImportDir = new QPushButton(QStringLiteral("导入 zip 目录…"), dlGroup);
        btnImportDir->setToolTip(QStringLiteral("把指定目录下所有 .zip 游戏包批量导入（文件名需为下载时的 hash 名或 <游戏名>.zip，同样做完整性校验）"));
        row->addWidget(hint, 1);
        row->addWidget(btnImportDir);
        dlLay->addLayout(row);
        connect(btnImportDir, &QPushButton::clicked, this, &SettingsDialog::importZipDir);
    }
    root->addWidget(dlGroup);

    // ---- Display group (two columns, each a vertical form) ----
    auto *dispGroup = new QGroupBox(QStringLiteral("默认显示参数（对所有游戏生效，单个游戏可在其详情里覆盖）"), this);
    auto *dispCols = new QHBoxLayout(dispGroup);
    dispCols->setSpacing(28);
    dispCols->setContentsMargins(12, 12, 12, 12);

    auto *leftForm = new QFormLayout();
    leftForm->setSpacing(10);
    leftForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    auto *rightForm = new QFormLayout();
    rightForm->setSpacing(10);
    rightForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    // Left column: display
    m_fullscreen = new QCheckBox(QStringLiteral("启动时全屏"), dispGroup);
    leftForm->addRow(QStringLiteral("显示模式"), m_fullscreen);

    m_resolution = new QComboBox(dispGroup);
    m_resolution->addItems({QStringLiteral("1024x768"), QStringLiteral("800x600"), QStringLiteral("1280x960"),
                            QStringLiteral("1600x1200"), QStringLiteral("original")});
    leftForm->addRow(QStringLiteral("窗口分辨率"), m_resolution);

    m_aspect = new QCheckBox(QStringLiteral("保持 4:3 显示比例"), dispGroup);
    leftForm->addRow(QStringLiteral("画面比例"), m_aspect);

    // Right column: input / audio / performance
    m_autolock = new QCheckBox(QStringLiteral("鼠标进入窗口时自动锁定"), dispGroup);
    rightForm->addRow(QStringLiteral("鼠标"), m_autolock);

    m_sound = new QCheckBox(QStringLiteral("启用声音"), dispGroup);
    rightForm->addRow(QStringLiteral("音效"), m_sound);

    m_cycles = new QComboBox(dispGroup);
    m_cycles->setEditable(true);
    m_cycles->addItems({QStringLiteral("auto"), QStringLiteral("max"), QStringLiteral("3000"),
                        QStringLiteral("10000"), QStringLiteral("20000"), QStringLiteral("30000"),
                        QStringLiteral("50000")});
    rightForm->addRow(QStringLiteral("CPU 速度 (cycles)"), m_cycles);

    m_memsize = new QSpinBox(dispGroup);
    m_memsize->setRange(0, 128);
    m_memsize->setSingleStep(4);
    m_memsize->setSuffix(QStringLiteral(" MB"));
    m_memsize->setSpecialValueText(QStringLiteral("跟随游戏默认"));
    rightForm->addRow(QStringLiteral("内存"), m_memsize);

    dispCols->addLayout(leftForm, 1);
    dispCols->addLayout(rightForm, 1);
    root->addWidget(dispGroup);

    // ---- Actions ----
    auto *actRow = new QHBoxLayout();
    auto *btnRefresh = new QPushButton(QStringLiteral("刷新元数据"), this);
    btnRefresh->setToolTip(QStringLiteral("重新下载并校验 games.json 与 meta.json"));
    auto *btnShortcuts = new QPushButton(QStringLiteral("为全部已安装游戏创建快捷方式"), this);
    auto *btnOpenGames = new QPushButton(QStringLiteral("打开游戏目录"), this);
    auto *btnOpenCache = new QPushButton(QStringLiteral("打开缓存目录"), this);
    actRow->addWidget(btnRefresh);
    actRow->addWidget(btnShortcuts);
    actRow->addStretch();
    actRow->addWidget(btnOpenGames);
    actRow->addWidget(btnOpenCache);
    root->addLayout(actRow);

    connect(btnRefresh, &QPushButton::clicked, this, &SettingsDialog::refreshMetadata);
    connect(btnShortcuts, &QPushButton::clicked, this, &SettingsDialog::createAllShortcuts);
    connect(btnOpenGames, &QPushButton::clicked, this, [this]() {
        QString p = AppPaths::resolveInputPath(m_gamesDir->text());
        if (p.isEmpty()) p = AppPaths::gamesDir();
        AppPaths::ensureDir(p);
        QDesktopServices::openUrl(QUrl::fromLocalFile(p));
    });
    connect(btnOpenCache, &QPushButton::clicked, this, [this]() {
        QString p = AppPaths::resolveInputPath(m_cacheDir->text());
        if (p.isEmpty()) p = AppPaths::cacheDir();
        AppPaths::ensureDir(p);
        QDesktopServices::openUrl(QUrl::fromLocalFile(p));
    });

    auto *bottom = new QHBoxLayout();
    bottom->addStretch();
    auto *btnCancel = new QPushButton(QStringLiteral("取消"), this);
    auto *btnSave = new QPushButton(QStringLiteral("保存"), this);
    btnSave->setObjectName(QStringLiteral("primaryButton"));
    bottom->addWidget(btnCancel);
    bottom->addWidget(btnSave);
    root->addLayout(bottom);

    connect(btnCancel, &QPushButton::clicked, this, &SettingsDialog::reject);
    connect(btnSave, &QPushButton::clicked, this, &SettingsDialog::save);

    load();
}

void SettingsDialog::load()
{
    m_gamesDir->setText(AppPaths::displayPath(AppPaths::gamesDir()));
    m_cacheDir->setText(AppPaths::displayPath(AppPaths::cacheDir()));
    m_shortcutsDir->setText(AppPaths::displayPath(AppPaths::shortcutsDir()));
    m_dosboxPath->setText(AppPaths::displayPath(AppPaths::dosboxExe()));

    const DisplayOptions o = AppSettings::instance().globalDisplay();
    m_fullscreen->setChecked(o.fullscreen);
    m_aspect->setChecked(o.aspect);
    m_autolock->setChecked(o.autolock);
    m_sound->setChecked(o.sound);
    int idx = m_resolution->findText(o.windowResolution);
    if (idx < 0) { m_resolution->setEditable(true); m_resolution->setEditText(o.windowResolution); }
    else m_resolution->setCurrentIndex(idx);
    m_cycles->setEditText(o.cycles);
    m_memsize->setValue(o.memsize);
    m_keepZips->setChecked(AppSettings::instance().keepGameZips());
    updateDosboxStatus();
}

void SettingsDialog::updateDosboxStatus()
{
    QString p = AppPaths::resolveInputPath(m_dosboxPath->text());
    if (p.isEmpty()) p = AppPaths::appDir() + QStringLiteral("/dosbox/dosbox-x.exe");
    const QFileInfo fi(p);
    if (fi.exists() && fi.size() > 1024 * 1024) {
        m_dosboxStatus->setText(QStringLiteral("● 已就绪：%1").arg(AppPaths::displayPath(fi.absoluteFilePath())));
    } else {
        m_dosboxStatus->setText(QStringLiteral("● 未检测到 DOSBox-X，首次启动游戏时会自动下载"));
    }
}

void SettingsDialog::browseGamesDir()
{
    const QString start = AppPaths::resolveInputPath(m_gamesDir->text());
    const QString d = QFileDialog::getExistingDirectory(this, QStringLiteral("选择游戏目录"),
                                                        start.isEmpty() ? AppPaths::gamesDir() : start);
    if (!d.isEmpty()) m_gamesDir->setText(AppPaths::displayPath(d));
}

void SettingsDialog::browseCacheDir()
{
    const QString start = AppPaths::resolveInputPath(m_cacheDir->text());
    const QString d = QFileDialog::getExistingDirectory(this, QStringLiteral("选择缓存目录"),
                                                        start.isEmpty() ? AppPaths::cacheDir() : start);
    if (!d.isEmpty()) m_cacheDir->setText(AppPaths::displayPath(d));
}

void SettingsDialog::browseShortcutsDir()
{
    const QString start = AppPaths::resolveInputPath(m_shortcutsDir->text());
    const QString d = QFileDialog::getExistingDirectory(this, QStringLiteral("选择快捷方式目录"),
                                                        start.isEmpty() ? AppPaths::shortcutsDir() : start);
    if (!d.isEmpty()) m_shortcutsDir->setText(AppPaths::displayPath(d));
}

void SettingsDialog::browseDosboxExe()
{
    const QString start = AppPaths::resolveInputPath(m_dosboxPath->text());
    const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("选择 dosbox-x.exe"),
                                                   start.isEmpty() ? AppPaths::dosboxDir() : QFileInfo(start).absolutePath(),
                                                   QStringLiteral("DOSBox-X (dosbox-x.exe);;可执行文件 (*.exe)"));
    if (!f.isEmpty()) {
        m_dosboxPath->setText(AppPaths::displayPath(f));
        updateDosboxStatus();
    }
}

void SettingsDialog::downloadDosbox()
{
    DownloadDialog dlg(QStringLiteral("下载 DOSBox-X"),
                       QStringLiteral("正在下载 DOSBox-X 便携版（约 44 MB），完成后会校验 SHA-256 与压缩包完整性并解压到程序目录。"),
                       this);
    dlg.setCancelVisible(false);
    QString err;
    bool ok = false;
    QTimer::singleShot(80, &dlg, [&]() {
        ok = DosBoxManager::instance().downloadAndInstall(&err,
            [&](qint64 r, qint64 t) { dlg.setProgress(r, t); },
            [&](const QString &s) { dlg.setStatus(s); });
        dlg.allowClose(true);
        if (ok) dlg.accept();
        else dlg.setStatus(QStringLiteral("下载失败：%1").arg(err));
    });
    dlg.exec();
    if (ok) {
        m_dosboxPath->setText(AppPaths::displayPath(AppPaths::dosboxDir() + QStringLiteral("/dosbox-x.exe")));
        updateDosboxStatus();
        QMessageBox::information(this, QStringLiteral("完成"), QStringLiteral("DOSBox-X 已下载并通过校验。"));
    } else {
        QMessageBox::warning(this, QStringLiteral("下载失败"), err);
    }
}

void SettingsDialog::refreshMetadata()
{
    DownloadDialog dlg(QStringLiteral("刷新元数据"),
                       QStringLiteral("正在重新下载 games.json 与 meta.json…"), this);
    dlg.setCancelVisible(false);
    QString err;
    bool ok = false;
    bool metaMissing = false;
    QTimer::singleShot(80, &dlg, [&]() {
        ok = MetadataFetcher::fetch(&err,
            [&](qint64 r, qint64 t) { dlg.setProgress(r, t); },
            [&](const QString &s) { dlg.setStatus(s); },
            true, &metaMissing);
        dlg.allowClose(true);
        if (ok) dlg.accept();
        else dlg.setStatus(QStringLiteral("刷新失败：%1").arg(err));
    });
    dlg.exec();
    if (!ok) {
        QMessageBox::warning(this, QStringLiteral("刷新失败"), err);
        return;
    }
    QString lerr;
    if (MetadataStore::instance().loadFromCache(&lerr)) {
        emit metadataRefreshed();
        QMessageBox::information(this, QStringLiteral("已刷新"),
            metaMissing ? QStringLiteral("games.json 已更新；meta.json 下载失败，简介与在线安装暂不可用。")
                        : QStringLiteral("元数据已更新并通过校验，共 %1 款游戏。").arg(MetadataStore::instance().count()));
    } else {
        QMessageBox::warning(this, QStringLiteral("加载失败"), lerr);
    }
}

void SettingsDialog::createAllShortcuts()
{
    QString dir = AppPaths::resolveInputPath(m_shortcutsDir->text());
    if (dir.isEmpty()) dir = AppPaths::shortcutsDir();
    const auto installed = InstallStore::instance().installedList();
    if (installed.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("还没有已安装的游戏。"));
        return;
    }
    int ok = 0;
    QStringList failed;
    for (const InstalledGame &ig : installed) {
        const Game *g = MetadataStore::instance().find(ig.identifier);
        if (!g) continue;
        QString err;
        if (ShortcutManager::createShortcut(*g, dir, &err)) ++ok;
        else failed << QStringLiteral("%1：%2").arg(g->displayName(), err);
    }
    QString msg = QStringLiteral("已在 %1 创建 %2 个快捷方式。").arg(AppPaths::displayPath(dir)).arg(ok);
    if (!failed.isEmpty()) msg += QStringLiteral("\n失败 %1 个：\n%2").arg(failed.size()).arg(failed.join('\n'));
    QMessageBox::information(this, QStringLiteral("创建快捷方式"), msg);
}

void SettingsDialog::importZipDir()
{
    const QString start = QDir(AppPaths::zipsDir()).exists() ? AppPaths::zipsDir() : AppPaths::cacheDir();
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("选择包含游戏 zip 的目录"), start);
    if (dir.isEmpty()) return;
    const QStringList zips = QDir(dir).entryList({QStringLiteral("*.zip")}, QDir::Files);
    if (zips.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("导入 zip 目录"),
                                 QStringLiteral("目录 %1 下没有 .zip 文件。").arg(AppPaths::displayPath(dir)));
        return;
    }

    DownloadDialog dlg(QStringLiteral("导入 zip 目录"),
                       QStringLiteral("正在导入目录 %1 中的 %2 个 zip 包…").arg(AppPaths::displayPath(dir)).arg(zips.size()),
                       this);
    dlg.setCancelVisible(true);
    bool cancelled = false;
    connect(&dlg, &DownloadDialog::cancelRequested, this, [&cancelled]() { cancelled = true; });

    ImportZipResult res;
    QTimer::singleShot(80, &dlg, [&]() {
        res = DownloadManager::importZipDirectory(dir, [&](const QString &name, int idx, int total) {
            if (cancelled) return false;
            dlg.setIndeterminate(QStringLiteral("正在校验并导入（%1/%2）：%3").arg(idx).arg(total).arg(name));
            QCoreApplication::processEvents();
            return true;
        });
        dlg.allowClose(true);
        dlg.accept();
    });
    dlg.exec();

    QStringList lines;
    lines << (res.cancelled ? QStringLiteral("导入已取消：已成功导入 %1 个游戏。").arg(res.imported.size())
                            : QStringLiteral("导入完成：成功 %1 个游戏。").arg(res.imported.size()));
    if (!res.failed.isEmpty())
        lines << QStringLiteral("失败 %1 个：\n%2").arg(res.failed.size()).arg(res.failed.join(QStringLiteral("\n")));
    if (!res.unmatched.isEmpty())
        lines << QStringLiteral("未匹配到游戏 %1 个（文件名需为下载时的 hash 名或 <游戏名>.zip）：\n%2")
                     .arg(res.unmatched.size()).arg(res.unmatched.join(QStringLiteral("、")));
    if (!res.duplicates.isEmpty())
        lines << QStringLiteral("重复跳过 %1 个：%2").arg(res.duplicates.size()).arg(res.duplicates.join(QStringLiteral("、")));
    QMessageBox box(res.failed.isEmpty() ? QMessageBox::Information : QMessageBox::Warning,
                    QStringLiteral("导入 zip 目录"), lines.join(QStringLiteral("\n\n")), QMessageBox::Ok, this);
    box.exec();
}

void SettingsDialog::save()
{
    AppSettings &s = AppSettings::instance();
    const QString gd = AppPaths::resolveInputPath(m_gamesDir->text());
    const QString cd = AppPaths::resolveInputPath(m_cacheDir->text());
    const QString sd = AppPaths::resolveInputPath(m_shortcutsDir->text());
    const QString dp = AppPaths::resolveInputPath(m_dosboxPath->text());
    const QString defGames = QDir::cleanPath(AppPaths::appDir() + QStringLiteral("/games"));
    const QString defCache = QDir::cleanPath(AppPaths::appDir() + QStringLiteral("/cache"));
    const QString defDosbox = QDir::cleanPath(AppPaths::appDir() + QStringLiteral("/dosbox/dosbox-x.exe"));
    const QString defDesktop = QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation));
    s.setGamesDir((gd.isEmpty() || gd.compare(defGames, Qt::CaseInsensitive) == 0) ? QString() : gd);
    s.setCacheDir((cd.isEmpty() || cd.compare(defCache, Qt::CaseInsensitive) == 0) ? QString() : cd);
    s.setShortcutsDir((sd.isEmpty() || sd.compare(defDesktop, Qt::CaseInsensitive) == 0) ? QString() : sd);
    s.setDosboxPath((dp.isEmpty() || dp.compare(defDosbox, Qt::CaseInsensitive) == 0) ? QString() : dp);

    DisplayOptions o;
    o.fullscreen = m_fullscreen->isChecked();
    o.aspect = m_aspect->isChecked();
    o.autolock = m_autolock->isChecked();
    o.sound = m_sound->isChecked();
    o.windowResolution = m_resolution->currentText().trimmed();
    o.cycles = m_cycles->currentText().trimmed();
    if (o.cycles.isEmpty()) o.cycles = QStringLiteral("auto");
    o.memsize = m_memsize->value();
    s.setGlobalDisplay(o);
    s.setKeepGameZips(m_keepZips->isChecked());
    s.setTheme(m_themeCombo->currentData().toString());
    s.sync();

    AppPaths::ensureCoreDirs();
    accept();
}

void SettingsDialog::reject()
{
    // Roll back any live theme preview to the mode active when the dialog opened.
    if (Theme::currentMode() != (m_initialThemeIndex == 1 ? Theme::Mode::Light : Theme::Mode::Dark)) {
        Theme::applyToApplication(qApp, m_initialThemeIndex == 1 ? Theme::Mode::Light : Theme::Mode::Dark);
    }
    QDialog::reject();
}
