#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include <functional>
#include "Models.h"

class DownloadJob;

/** @brief 游戏包校验、解压与可执行文件的定位结果。 */
struct ExtractResult {
    bool ok = false;                       ///< 是否成功
    QString error;                         ///< 失败原因
    QString dirName;                       ///< 安装目录名（ASCII）
    QString rootRel = QStringLiteral("."); ///< DOSBox 应挂载为 C: 的相对子目录
    QString executable;                    ///< 定位到的可执行文件名
    qint64 size = 0;                       ///< 安装后总字节数
};

/** @brief 批量导入本地 zip 目录的统计结果。 */
struct ImportZipResult {
    QStringList imported;    ///< 成功导入游戏的 identifier
    QStringList unmatched;   ///< 未匹配到任何游戏的 zip 文件名
    QStringList duplicates;  ///< 本轮已处理过同一游戏的重复 zip 文件名
    QStringList failed;      ///< "文件名：错误" 形式的失败项
    bool cancelled = false;  ///< 是否被用户取消
};

/** @brief 游戏下载、校验、解压、安装与本地 zip 导入的调度单例。 */
class DownloadManager : public QObject {
    Q_OBJECT
public:
    /** @brief 获取全局唯一实例。 */
    static DownloadManager &instance();

    bool isDownloading(const QString &identifier) const; ///< 指定游戏是否正在下载
    qint64 received(const QString &identifier) const;    ///< 已下载字节数
    qint64 total(const QString &identifier) const;       ///< 下载总字节数（-1 未知）
    QString stage(const QString &identifier) const;      ///< 当前阶段描述文本

    /** @brief 启动某游戏的下载 → 校验 → 解压 → 安装全流程（异步）。 */
    void startGame(const Game &g);
    /** @brief 取消指定游戏的下载任务。 */
    void cancelGame(const QString &identifier);

    /**
     * @brief 校验 zip（全条目 CRC）、解压到 `<gamesDir>`/`<asciiDir>`、定位可执行文件并记录清单。
     * @details 线程安全（不触碰共享 UI 状态），可在工作线程调用。
     */
    static ExtractResult extractAndPrepare(const Game &g, const QString &zipPath);

    /** @brief 同步导入单个本地 zip（校验并安装），适合 UI 配合忙光标使用。 */
    static bool installLocalZip(const Game &g, const QString &zipPath, QString *err);

    /**
     * @brief 导入目录内所有能按文件名匹配到游戏的 *.zip。
     * @details 匹配规则为 `<binary_jsdos>` 或 `<identifier>`.zip。
     * @param dir 待扫描的 zip 目录。
     * @param onProgress 每文件回调 (文件名, 1基序号, 总数)，返回 false 可在文件间取消。
     */
    static ImportZipResult importZipDirectory(
        const QString &dir,
        const std::function<bool(const QString &, int, int)> &onProgress = {});

    /**
     * @brief 在解压根目录内查找可执行文件（大小写不敏感，可位于子目录）。
     * @param root 解压根目录。
     * @param exeName 期望的可执行文件名（可为空）。
     * @param rootRelOut 输出找到的可执行文件相对 root 的目录（"." 表示根目录）。
     * @return 可执行文件名，未找到返回空串。
     */
    static QString findExecutable(const QString &root, const QString &exeName, QString *rootRelOut = nullptr);

signals:
    void gameStarted(const QString &identifier);                                    ///< 开始下载
    void gameProgress(const QString &identifier, qint64 recv, qint64 total);         ///< 下载进度
    void gameStage(const QString &identifier, const QString &stage);                 ///< 阶段变化
    void gameFinished(const QString &identifier, bool ok, const QString &error);     ///< 流程结束

private:
    DownloadManager() = default;
    /** @brief 单个进行中的下载任务状态。 */
    struct Task {
        Game game;
        DownloadJob *job = nullptr;
        qint64 recv = 0;
        qint64 total = -1;
        QString stage;
    };
    QHash<QString, Task> m_tasks; ///< identifier -> 任务
};
