#pragma once

#include <QDialog>
#include "Models.h"

class QLabel;
class QTextBrowser;
class QProgressBar;
class QPushButton;
class QVBoxLayout;
class QWidget;

class DetailDialog : public QDialog {
    Q_OBJECT
public:
    explicit DetailDialog(const Game &game, QWidget *parent = nullptr);

    // 本地 zip 导入对话框的名称过滤器：默认只显示名称含游戏名的 zip，可切换「全部 zip」。
    static QString localZipFilter(const QString &gameName);

signals:
    void launchRequested(const QString &identifier);
    void dataChanged(const QString &identifier);

private slots:
    void refreshState();
    void onProgress(const QString &id, qint64 recv, qint64 total);
    void onFinished(const QString &id, bool ok, const QString &error);
    void onCoverReady(const QString &key);

private:
    void updateCover();
    void startDownload(bool launchAfter);
    void doUninstall();
    void doCreateShortcut();
    void doImportLocalZip();
    void openSettings();
    void openConfEditor();

    Game m_game;
    QLabel *m_cover = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_subtitle = nullptr;
    QLabel *m_chips = nullptr;
    QLabel *m_keymaps = nullptr;
    QTextBrowser *m_desc = nullptr;
    QWidget *m_progressBox = nullptr;
    QLabel *m_progLabel = nullptr;
    QProgressBar *m_bar = nullptr;
    QWidget *m_buttonBox = nullptr;
    QVBoxLayout *m_buttonLayout = nullptr;
    bool m_launchAfter = false;
    bool m_wasDownloading = false;
};
