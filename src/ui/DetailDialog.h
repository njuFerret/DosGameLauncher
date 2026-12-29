#pragma once

#include <QDialog>
#include "Models.h"

class QLabel;
class QTextBrowser;
class QProgressBar;
class QPushButton;
class QVBoxLayout;
class QWidget;

/** @brief 游戏详情对话框：封面、简介、下载/启动/卸载、快捷方式、本地 zip 导入与配置编辑入口。 */
class DetailDialog : public QDialog {
    Q_OBJECT
public:
    explicit DetailDialog(const Game &game, QWidget *parent = nullptr);

    /**
     * @brief 生成本地 zip 导入对话框的名称过滤器。
     * @details 默认只显示名称含游戏名的 zip（"`<游戏名>` (*`<游戏名>`*.zip);;全部 zip (*.zip)"），
     *          剔除文件名元字符，可切换为「全部 zip」。
     */
    static QString localZipFilter(const QString &gameName);

signals:
    void launchRequested(const QString &identifier); ///< 请求启动游戏
    void dataChanged(const QString &identifier);     ///< 安装/卸载后通知外部刷新

private slots:
    void refreshState();                                                    ///< 按当前安装/下载状态刷新按钮
    void onProgress(const QString &id, qint64 recv, qint64 total);          ///< 下载进度
    void onFinished(const QString &id, bool ok, const QString &error);      ///< 下载结束
    void onCoverReady(const QString &key);                                  ///< 封面就绪刷新显示

private:
    void updateCover();          ///< 更新封面显示
    void startDownload(bool launchAfter); ///< 启动下载（完成后可选自动启动）
    void doUninstall();          ///< 卸载游戏
    void doCreateShortcut();     ///< 创建桌面快捷方式
    void doImportLocalZip();     ///< 导入本地 zip
    void openSettings();         ///< 打开全局设置
    void openConfEditor();       ///< 打开 conf 编辑器

    Game m_game;                 ///< 当前游戏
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
    bool m_launchAfter = false;  ///< 下载完成后是否自动启动
    bool m_wasDownloading = false; ///< 上次刷新时是否处于下载中
};
