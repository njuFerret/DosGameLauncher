#pragma once

#include <QObject>
#include <QUrl>
#include <QList>
#include <QString>
#include <QNetworkAccessManager>

class QNetworkReply;
class QFile;

/**
 * @brief 单个 URL 下载任务，支持多个候选 URL 顺序重试与进度上报。
 * @details 始终先写入 `<dest>`.part，仅在 HTTP 2xx 且非空时原子重命名为目标文件，
 *          保证部分下载不会被误认为完整文件。
 */
class DownloadJob : public QObject {
    Q_OBJECT
public:
    explicit DownloadJob(QObject *parent = nullptr);
    ~DownloadJob() override;

    /**
     * @brief 启动下载并依次尝试 urls，最终保存到 destFile。
     * @param urls 候选地址列表（主地址优先，其余为兜底）。
     * @param destFile 最终目标文件路径。
     */
    void start(const QList<QUrl> &urls, const QString &destFile);
    /** @brief 中止当前下载并清理 .part 临时文件。 */
    void abort();
    bool isRunning() const { return m_running; } ///< 是否正在下载

signals:
    void progress(qint64 received, qint64 total);   ///< 下载进度（已收字节 / 总字节，-1 表示未知）
    void finished(bool ok, const QString &error);   ///< 下载结束（是否成功 / 错误信息）

private slots:
    void onReadyRead();   ///< 读取一块数据写入 .part
    void onFinished();    ///< 单个请求结束，成功则提交文件或尝试下一地址
    void onMeta();        ///< 从响应头解析 Content-Length

private:
    void startNext();               ///< 开始下一个候选 URL
    void fail(const QString &err);  ///< 记录错误并转到下一个 URL
    void cleanup();                 ///< 关闭并删除临时文件与 reply

    QNetworkAccessManager m_nam;
    QNetworkReply *m_reply = nullptr;
    QFile *m_file = nullptr;
    QList<QUrl> m_urls;
    int m_urlIndex = 0;
    QString m_dest;
    QString m_part;
    bool m_running = false;
    bool m_aborted = false;
    qint64 m_received = 0;
    qint64 m_total = -1;
    QString m_lastError;
};

/** @brief 各类资源的下载地址编排（主地址经 gh-proxy 加速，备用为直连）。 */
namespace Urls {
QList<QUrl> gamesJson();                                              ///< games.json 候选地址
QList<QUrl> metaJson();                                               ///< meta.json 候选地址
QList<QUrl> cover(const QString &image);                              ///< 封面图候选地址（api.dos.lol）
QList<QUrl> coverFromRepo(const QString &identifier, const QString &coverFilename); ///< 仓库封面候选地址
QList<QUrl> gameZip(const QString &binaryJsDos);                      ///< 游戏包候选地址（binary.dos.lol）
QList<QUrl> dosboxX();                                                ///< DOSBox-X 便携包候选地址
QString dosboxXSha256();                                              ///< DOSBox-X 包的固定 SHA-256
qint64 dosboxXSize();                                                 ///< DOSBox-X 包的固定字节数
}
