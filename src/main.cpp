#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QFont>
#include <QIcon>
#include <QMessageBox>
#include <QProcess>
#include <QTimer>

#include <windows.h>
#include <objbase.h>

#include "AppPaths.h"
#include "DosBoxManager.h"
#include "InstallStore.h"
#include "MetadataStore.h"
#include "SelfTest.h"
#include "Theme.h"
#include "ui/MainWindow.h"
#include "ui/DetailDialog.h"
#include "ui/FirstRunDialog.h"
#include "ui/SettingsDialog.h"

/**
 * @brief 快捷方式直启模式（--launch "<identifier>"）。
 * @details 不显示主窗口，直接启动 DOSBox-X；在其退出后备份存档。
 * @param identifier 要启动的游戏标识。
 * @return 成功返回 0，失败返回 1。
 */
static int runLaunchMode(const QString &identifier)
{
    QString err;
    if (!MetadataStore::instance().loadFromCache(&err)) {
        QMessageBox::warning(nullptr, QStringLiteral("中文 DOS 游戏"),
                             QStringLiteral("游戏目录缓存不可用，请先打开启动器完成首次数据下载。\n\n%1").arg(err));
        return 1;
    }
    InstallStore::instance().load();
    if (!InstallStore::instance().isInstalled(identifier)) {
        QMessageBox::warning(nullptr, QStringLiteral("中文 DOS 游戏"),
                             QStringLiteral("游戏尚未安装，请先打开启动器下载：\n%1").arg(identifier));
        return 1;
    }
    DosBoxManager &dbx = DosBoxManager::instance();
    if (!dbx.isInstalled()) {
        if (!dbx.ensureInstalled(nullptr)) {
            QMessageBox::warning(nullptr, QStringLiteral("DOSBox-X 准备失败"),
                                 dbx.property("lastError").toString());
            return 1;
        }
    }
    QProcess *proc = dbx.launch(identifier, &err);
    if (!proc) {
        QMessageBox::warning(nullptr, QStringLiteral("启动失败"), err);
        return 1;
    }
    QEventLoop loop;
    QObject::connect(proc, &QProcess::finished, [&](int, QProcess::ExitStatus) {
        InstallStore::instance().backupSaves(identifier);
        loop.quit();
    });
    loop.exec();
    delete proc;
    return 0;
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("DosGameLauncher"));
    QCoreApplication::setApplicationName(QStringLiteral("DosGameLauncher"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/app.ico")));

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    QFont font(QStringLiteral("Microsoft YaHei UI"), 9);
    app.setFont(font);
    const Theme::Mode themeMode = Theme::fromName(AppSettings::instance().theme());
    Theme::applyToApplication(&app, themeMode);
    Theme::installDarkTitleBars(&app);

    const QStringList args = app.arguments();
    if (args.contains(QStringLiteral("--selftest"))) {
        return runSelfTest();
    }
    if (args.contains(QStringLiteral("--launch"))) {
        const int i = args.indexOf(QStringLiteral("--launch"));
        const QString id = (i + 1 < args.size()) ? args.at(i + 1) : QString();
        if (id.isEmpty()) return 1;
        return runLaunchMode(id);
    }

    AppPaths::ensureCoreDirs();
    MainWindow w;
    if (!w.initialize()) return 0;
    w.show();

    // Developer aid: --shot-detail <identifier> <file.png>
    if (args.contains(QStringLiteral("--shot-detail"))) {
        const int i = args.indexOf(QStringLiteral("--shot-detail"));
        const QString id = (i + 1 < args.size()) ? args.at(i + 1) : QString();
        const QString path = (i + 2 < args.size()) ? args.at(i + 2) : QString();
        const Game *g = MetadataStore::instance().find(id);
        if (g && !path.isEmpty()) {
            auto *dlg = new DetailDialog(*g, nullptr);
            dlg->show();
            QTimer::singleShot(5000, &app, [dlg, path, &app]() {
                dlg->grab().save(path, "PNG");
                dlg->close();
                app.quit();
            });
            return app.exec();
        }
    }
    // Developer aid: --shot-firstrun <file.png>
    if (args.contains(QStringLiteral("--shot-firstrun"))) {
        const int i = args.indexOf(QStringLiteral("--shot-firstrun"));
        const QString path = (i + 1 < args.size()) ? args.at(i + 1) : QString();
        if (!path.isEmpty()) {
            auto *dlg = new FirstRunDialog(nullptr);
            dlg->show();
            QTimer::singleShot(2500, &app, [dlg, path, &app]() {
                dlg->grab().save(path, "PNG");
                dlg->close();
                app.quit();
            });
            return app.exec();
        }
    }
    // Developer aid: --shot-settings <file.png>
    if (args.contains(QStringLiteral("--shot-settings"))) {
        const int i = args.indexOf(QStringLiteral("--shot-settings"));
        const QString path = (i + 1 < args.size()) ? args.at(i + 1) : QString();
        if (!path.isEmpty()) {
            auto *dlg = new SettingsDialog(nullptr);
            dlg->show();
            QTimer::singleShot(2500, &app, [dlg, path, &app]() {
                dlg->grab().save(path, "PNG");
                dlg->close();
                app.quit();
            });
            return app.exec();
        }
    }
    // Developer aid: --shot <file.png> renders the main window to an image and exits.
    if (args.contains(QStringLiteral("--shot"))) {
        const int i = args.indexOf(QStringLiteral("--shot"));
        const QString path = (i + 1 < args.size()) ? args.at(i + 1) : QString();
        if (!path.isEmpty()) {
            QTimer::singleShot(14000, &app, [&w, path, &app]() {
                w.grab().save(path, "PNG");
                app.quit();
            });
        }
    }
    return app.exec();
}
