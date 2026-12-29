#pragma once

#include <QObject>
#include <QVector>
#include <QHash>
#include <QString>
#include "Models.h"

/** @brief 游戏元数据仓库单例：校验并合并 cache/games.json 与 cache/meta.json。 */
class MetadataStore : public QObject {
    Q_OBJECT
public:
    /** @brief 获取全局唯一实例。 */
    static MetadataStore &instance();

    /**
     * @brief 从缓存目录加载 games.json（可选 meta.json），校验并合并到内存。
     * @param err 失败时输出错误信息。
     * @return 全部校验通过并返回 true；否则返回 false。
     */
    bool loadFromCache(QString *err = nullptr);
    /** @brief 清空内存中的游戏列表与索引。 */
    void clear();

    const QVector<Game> &games() const { return m_games; } ///< 按仓库原顺序排列的游戏列表
    int count() const { return m_games.size(); }           ///< 游戏总数
    /** @brief 按 identifier 查找游戏，未找到返回 nullptr。 */
    const Game *find(const QString &identifier) const;
    /** @brief 返回 identifier 在游戏列表中的下标，未找到返回 -1。 */
    int indexOf(const QString &identifier) const;

    /**
     * @brief 校验 games.json 原始内容的结构合法性。
     * @param data JSON 原始字节。
     * @param err 输出错误信息。
     * @param countOut 输出游戏条目数。
     */
    static bool validateGamesJson(const QByteArray &data, QString *err = nullptr, int *countOut = nullptr);
    /**
     * @brief 校验 meta.json 原始内容的结构合法性。
     * @param data JSON 原始字节。
     * @param err 输出错误信息。
     * @param countOut 输出游戏条目数。
     */
    static bool validateMetaJson(const QByteArray &data, QString *err = nullptr, int *countOut = nullptr);

    QString cacheDir() const;       ///< 当前缓存目录
    bool hasMeta() const { return m_hasMeta; } ///< 是否已成功载入 meta.json

signals:
    void reloaded();  ///< 元数据重新加载完成后发出

private:
    MetadataStore() = default;
    QVector<Game> m_games;       ///< 游戏列表（保持仓库顺序）
    QHash<QString, int> m_index; ///< identifier -> 下标
    bool m_hasMeta = false;      ///< meta.json 是否可用
};
