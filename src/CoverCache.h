#pragma once

#include <QObject>
#include <QPixmap>
#include <QImage>
#include <QHash>
#include <QSet>
#include <QQueue>
#include <QStringList>
#include "Models.h"

class DownloadJob;

/** @brief 封面图的内存 + 磁盘两级缓存，按需从 images.dos.lol（或仓库 img 目录）懒加载。 */
class CoverCache : public QObject {
    Q_OBJECT
public:
    /** @brief 获取全局唯一实例。 */
    static CoverCache &instance();

    /** @brief 计算某游戏封面的缓存键（coverImage hash 或 repo_`<md5>`_`<file>`）。 */
    QString keyFor(const Game &g) const;
    /** @brief 缓存键对应的磁盘文件路径：`<cache>`/covers/`<key>`。 */
    QString filePath(const QString &key) const;

    /**
     * @brief 返回缩放到 size 内的封面 Pixmap（等比、居中裁切填满）。
     * @details 未缓存时在有网络元数据时调度下载并立即返回渐变占位图。
     */
    QPixmap coverPixmap(const Game &g, const QSize &size);
    /** @brief 返回原尺寸封面图（供对话框/图标转换）；不可用返回空 QImage。 */
    QImage coverImage(const Game &g);

    bool isCached(const QString &key) const; ///< 指定 key 是否已落盘缓存
    bool isFailed(const QString &key) const; ///< 指定 key 是否下载失败过
    /** @brief 将某游戏的封面加入下载队列。 */
    void request(const Game &g);
    /** @brief 清空失败记录，允许重新尝试下载。 */
    void clearFailures();

signals:
    void coverReady(const QString &key);  ///< 封面下载并解码成功后发出

private:
    CoverCache();
    /** @brief 生成带首字与渐变背景的占位图。 */
    QPixmap placeholder(const QString &name, const QSize &size);
    /** @brief 消耗下载队列，限制最大并发数。 */
    void processQueue();

    QHash<QString, QPixmap> m_pixCache;      ///< key -> 缩放后 Pixmap
    QHash<QString, QImage> m_imgCache;       ///< key -> 原图
    QHash<QString, Game> m_games;            ///< key -> 游戏（供排队请求使用）
    QQueue<QString> m_queue;                 ///< 待下载 key 队列
    QSet<QString> m_queued;                  ///< 已入队 key
    QSet<QString> m_inflight;                ///< 下载中 key
    QSet<QString> m_failed;                  ///< 下载失败 key
    QHash<DownloadJob *, QString> m_jobs;    ///< 任务 -> key
    int m_active = 0;                        ///< 当前并发下载数
    static constexpr int kMaxConcurrent = 4; ///< 最大并发下载数
};
