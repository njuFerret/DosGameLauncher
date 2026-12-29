#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include "Models.h"

/** @brief 已安装游戏索引、安装目录计算、清单记录与存档备份单例。 */
class InstallStore : public QObject {
    Q_OBJECT
public:
    /** @brief 获取全局唯一实例。 */
    static InstallStore &instance();

    /** @brief 从 data/install.json 加载已安装游戏（丢弃目录已消失的条目）。 */
    void load();
    /** @brief 将当前已安装索引写回 data/install.json。 */
    void save();

    bool isInstalled(const QString &identifier) const;       ///< 指定游戏是否已安装
    InstalledGame info(const QString &identifier) const;     ///< 获取安装信息
    int installedCount() const { return m_items.size(); }    ///< 已安装游戏数
    QList<InstalledGame> installedList() const { return m_items.values(); } ///< 所有安装信息

    /** @brief 磁盘上的游戏目录：`<gamesDir>`/`<dirName>`。 */
    QString gameDir(const QString &identifier) const;
    /** @brief DOSBox 应挂载为 C: 的目录：`<gameDir>`/`<rootRel>`。 */
    QString gameRoot(const QString &identifier) const;

    /** @brief 标记游戏已安装并写盘。 */
    void markInstalled(const InstalledGame &ig);
    /** @brief 移除安装记录并删除对应清单文件。 */
    void removeInstalled(const QString &identifier);
    /** @brief 设置/清除自定义 conf 标志。 */
    void setCustomConf(const QString &identifier, bool custom);

    /** @brief 由 identifier 生成 ASCII 目录名："g" + MD5(identifier).hex().left(10)。 */
    static QString asciiDirName(const QString &identifier);
    /** @brief 清理文件名中的非法字符，用于 .lnk 与存档目录名。 */
    static QString sanitizeName(const QString &name);
    /** @brief 存档目录：`<app>`/saves/`<sanitizeName(identifier)>`。 */
    QString savesPath(const QString &identifier) const;

    /** @brief 安装后立即记录文件清单（size + mtime），供后续存档检测做基线。 */
    void recordManifest(const QString &identifier);
    /**
     * @brief 将游戏目录中新增/修改的文件备份到 `<app>`/saves/`<游戏名>`/。
     * @return 实际备份的文件数。
     */
    int backupSaves(const QString &identifier);

signals:
    void changed();  ///< 安装状态变化后发出

private:
    InstallStore() = default;
    /** @brief 清单文件路径：data/manifests/`<ascii>`.json。 */
    QString manifestPath(const QString &identifier) const;
    QHash<QString, InstalledGame> m_items; ///< identifier -> 安装信息
};
