#pragma once

#include <QString>
#include "Models.h"

/** @brief 集中计算程序各处目录与文件路径，并提供相对路径显示与输入解析。 */
class AppPaths {
public:
    static QString appDir();          ///< 可执行文件所在目录
    static QString dataDir();         ///< `<app>`/data
    static QString settingsFile();    ///< `<app>`/data/settings.ini
    static QString cacheDir();        ///< 可配置，默认 `<app>`/cache
    static QString coversDir();       ///< `<cache>`/covers
    static QString tmpDir();          ///< `<cache>`/tmp
    static QString zipsDir();         ///< `<cache>`/zips（保留的游戏 zip）
    static QString gamesDir();        ///< 可配置，默认 `<app>`/games
    static QString savesDir();        ///< `<app>`/saves
    static QString dosboxDir();       ///< `<app>`/dosbox
    static QString confDir();         ///< `<app>`/data/confs
    static QString iconDir();         ///< `<app>`/data/icons
    static QString manifestDir();     ///< `<app>`/data/manifests
    static QString installFile();     ///< `<app>`/data/install.json
    static QString overridesFile();   ///< `<app>`/data/overrides.json
    static QString dosboxExe();       ///< 配置的 DOSBox-X 路径，或 `<app>`/dosbox/dosbox-x.exe
    static QString shortcutsDir();    ///< 可配置，默认桌面

    /** @brief 幂等创建目录（path 为空时无操作）。 */
    static void ensureDir(const QString &path);
    /** @brief 创建所有核心运行目录（data、cache 各子目录、games、saves 等）。 */
    static void ensureCoreDirs();
    /** @brief 当路径含非 ASCII 字符时尝试转为 Windows 8.3 短路径，否则原样返回。 */
    static QString shortPath(const QString &path);

    /**
     * @brief 将绝对路径转为界面显示文本。
     * @details 程序目录内的路径显示为相对路径（如 `<app>`/cache -> "cache"，
     *          `<app>`/dosbox/dosbox-x.exe -> "dosbox\\dosbox-x.exe"）；程序目录外显示完整原生路径。
     */
    static QString displayPath(const QString &absPath);
    /** @brief 解析用户输入的路径：相对输入按程序目录解析，绝对输入规范化后返回。 */
    static QString resolveInputPath(const QString &text);
};

/** @brief 基于 data/settings.ini 的持久化应用设置，单例访问。 */
class AppSettings {
public:
    /** @brief 获取全局唯一实例。 */
    static AppSettings &instance();

    QString cacheDir() const;                  ///< 获取缓存目录配置值（空表示用默认）
    void setCacheDir(const QString &v);        ///< 设置缓存目录
    QString gamesDir() const;                  ///< 获取游戏目录配置值
    void setGamesDir(const QString &v);        ///< 设置游戏目录
    QString shortcutsDir() const;              ///< 获取快捷方式目录配置值
    void setShortcutsDir(const QString &v);    ///< 设置快捷方式目录
    QString dosboxPath() const;                ///< 获取 DOSBox-X 路径配置值
    void setDosboxPath(const QString &v);      ///< 设置 DOSBox-X 路径

    DisplayOptions globalDisplay() const;             ///< 读取全局显示选项（[display] 段）
    void setGlobalDisplay(const DisplayOptions &o);   ///< 写入全局显示选项

    bool keepGameZips() const;             ///< 是否保留下载的游戏 zip（默认 true）
    void setKeepGameZips(bool v);          ///< 设置是否保留游戏 zip

    QString theme() const;                 ///< 主题名，"dark"（默认）或 "light"
    void setTheme(const QString &v);       ///< 设置主题；dark 时移除 ini 键以保持配置干净

    /** @brief 获取置顶游戏的 identifier 列表（[pins] games）。 */
    QStringList pinnedGames() const;
    /** @brief 覆写置顶游戏列表；空列表时移除 ini 键。 */
    void setPinnedGames(const QStringList &ids);
    /** @brief 判断某游戏是否置顶。 */
    bool isPinned(const QString &identifier) const;
    /** @brief 设置或取消某游戏的置顶状态。 */
    void setPinned(const QString &identifier, bool pinned);

    /** @brief 将 QSettings 缓冲立即同步到磁盘。 */
    void sync();

private:
    AppSettings();
    QString m_file;  ///< settings.ini 路径
};
