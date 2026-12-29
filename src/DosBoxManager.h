#pragma once

#include <QObject>
#include <QString>
#include <functional>

class QWidget;
class QProcess;

/** @brief DOSBox-X 便携版的下载、校验、解压与游戏启动管理单例。 */
class DosBoxManager : public QObject {
    Q_OBJECT
public:
    /** @brief 获取全局唯一实例。 */
    static DosBoxManager &instance();

    bool isInstalled() const;       ///< 程序目录下是否已有可用的 dosbox-x.exe
    QString exePath() const;        ///< 当前 DOSBox-X 可执行文件路径
    QString dosboxDir() const;      ///< DOSBox-X 可执行文件所在目录

    /**
     * @brief 缺失时弹出进度框下载并安装 DOSBox-X（嵌套事件循环，阻塞至完成）。
     * @param parent 进度框的父窗口。
     * @return 安装完成后返回 true。
     */
    bool ensureInstalled(QWidget *parent);

    /**
     * @brief 无头下载与安装（供 --selftest 使用）。
     * @param err 输出错误。
     * @param onProgress 进度回调 (已下载字节, 总字节)。
     * @param onStage 阶段文本回调。
     */
    bool downloadAndInstall(QString *err,
                            std::function<void(qint64, qint64)> onProgress = {},
                            std::function<void(const QString &)> onStage = {});

    /** @brief 校验（精确大小 + SHA-256 + zip CRC）并解压 DOSBox-X 便携包。 */
    static bool verifyAndExtract(const QString &zipPath, QString *err);

    /**
     * @brief 准备每游戏配置（若未自定义）并启动 DOSBox-X。
     * @return 运行中的 QProcess（调用方负责释放），失败返回 nullptr 并设 err。
     */
    QProcess *launch(const QString &identifier, QString *err);

signals:
    void installed();  ///< DOSBox-X 安装就绪后发出

private:
    DosBoxManager() = default;
    /** @brief 以 "-noconsole -conf `<shortConf>`" 启动 DOSBox-X 进程。 */
    QProcess *startDosbox(const QString &confPath, QString *err);
};
