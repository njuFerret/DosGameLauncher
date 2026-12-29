#pragma once

#include <QDialog>
#include <QString>
#include <functional>

class QLabel;
class QProgressBar;
class QPushButton;

/** @brief 首次运行的元数据获取与导入。 */
namespace MetadataFetcher {

/**
 * @brief 下载 games.json 与 meta.json，校验后安装到缓存目录。
 * @details 嵌套事件循环阻塞；onProgress/onStage 在 UI 线程回调。
 * @param err 输出错误。
 * @param onProgress 进度回调 (已下载字节, 总字节)。
 * @param onStage 阶段文本回调。
 * @param allowMetaFailure 允许 meta.json 下载/校验失败。
 * @param metaMissing 输出 meta.json 是否缺失。
 */
bool fetch(QString *err,
           std::function<void(qint64, qint64)> onProgress = {},
           std::function<void(const QString &)> onStage = {},
           bool allowMetaFailure = false,
           bool *metaMissing = nullptr);

/** @brief 校验本地 games.json（及同级 meta.json）并复制到缓存目录。 */
bool importLocal(const QString &gamesJsonPath, QString *err);

} // namespace MetadataFetcher

/** @brief 首次运行对话框：引导用户下载或本地导入元数据。 */
class FirstRunDialog : public QDialog {
    Q_OBJECT
public:
    explicit FirstRunDialog(QWidget *parent = nullptr);

    /** @brief 确保存在有效元数据缓存（并载入 MetadataStore），否则弹出本对话框。 */
    static bool ensureMetadata(QWidget *parent);

private slots:
    void startDownload();  ///< 在线下载元数据
    void importLocal();    ///< 本地导入元数据

private:
    QLabel *m_status = nullptr;
    QProgressBar *m_bar = nullptr;
    QPushButton *m_btnDownload = nullptr;
    QPushButton *m_btnImport = nullptr;
    QPushButton *m_btnQuit = nullptr;
    bool m_busy = false;
};
