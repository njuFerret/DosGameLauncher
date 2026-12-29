#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <QHash>

/** @brief 一款中文 DOS 游戏的元数据聚合，由 games.json 与 meta.json 合并而成。 */
struct Game {
    QString identifier;        ///< 唯一标识（仓库主键）
    QString nameZh;            ///< 简体中文名，为空时回退为 identifier
    QString nameHant;          ///< 繁体中文名
    QString nameEn;            ///< 英文名
    QString executable;        ///< 启动可执行文件名（可能省略扩展名）
    QString type;              ///< 类型缩写，如 ACT / RPG / SIM
    int year = 0;              ///< 发行年份
    qint64 filesize = 0;       ///< 游戏包大小（字节）
    QString coverFilename;     ///< 来自 games.json 的仓库 img 目录封面文件名
    QString coverImage;        ///< 来自 api.dos.lol 的封面 hash（images.dos.lol/`<hash>`.webp）
    QString binaryJsDos;       ///< 来自 api.dos.lol 的游戏包 hash（binary.dos.lol/`<hash>`.zip）
    QString img;               ///< 包内 CD 镜像相对路径（iso/cue），来自 games.json
    QString cdrom;             ///< "no" 或空
    QString floppy;            ///< "a" / "b" / "no"
    QString description;       ///< 简体中文简介（来自 meta.json 的 description.zh-Hans）
    QString keymaps;           ///< 人类可读的按键说明（由 keymaps 对象拼接）
    QStringList cheats;        ///< 作弊码说明列表（由 cheats 对象拼接）
    int order = 0;             ///< 仓库原始顺序号（用于默认排序）
    QString pinyin;            ///< 显示名的拼音首字母（用于检索）

    /** @brief 返回用于界面显示的名称：简体中文名为空时取 identifier。 */
    QString displayName() const {
        return nameZh.isEmpty() ? identifier : nameZh;
    }

    /** @brief 将 filesize 格式化为 "KB" / "MB" / "GB" 文本；filesize <= 0 时返回空串。 */
    QString sizeText() const {
        if (filesize <= 0) return QString();
        if (filesize >= 1024LL * 1024 * 1024)
            return QString::number(filesize / 1024.0 / 1024.0 / 1024.0, 'f', 2) + QStringLiteral(" GB");
        if (filesize >= 1024LL * 1024)
            return QString::number(filesize / 1024.0 / 1024.0, 'f', 1) + QStringLiteral(" MB");
        return QString::number(filesize / 1024.0, 'f', 0) + QStringLiteral(" KB");
    }

    /** @brief 将类型缩写映射为中文标签；未知缩写原样返回。 */
    static QString typeLabel(const QString &t) {
        static const QHash<QString, QString> m = {
            {QStringLiteral("ACT"), QStringLiteral("动作")},
            {QStringLiteral("SIM"), QStringLiteral("模拟")},
            {QStringLiteral("RPG"), QStringLiteral("角色扮演")},
            {QStringLiteral("AVG"), QStringLiteral("冒险")},
            {QStringLiteral("PUZ"), QStringLiteral("益智")},
            {QStringLiteral("SLG"), QStringLiteral("策略")},
            {QStringLiteral("HGA"), QStringLiteral("棋牌")},
            {QStringLiteral("SPG"), QStringLiteral("体育")},
            {QStringLiteral("RTS"), QStringLiteral("即时战略")},
        };
        return m.value(t, t);
    }
};

/** @brief DOSBox-X 显示与运行选项，既用于全局默认，也用于单游戏覆盖。 */
struct DisplayOptions {
    bool fullscreen = false;                               ///< 是否全屏
    bool aspect = true;                                    ///< 是否保持宽高比（render/aspect）
    bool autolock = true;                                  ///< 是否自动锁定鼠标（sdl/autolock）
    bool sound = true;                                     ///< 是否开启音效（映射 mixer/nosound）
    QString cycles = QStringLiteral("auto");               ///< CPU 速度（cpu/cycles）
    int memsize = 0;                                       ///< 内存 MB，0 = 沿用 bundle 值或默认 16
    QString windowResolution = QStringLiteral("1024x768"); ///< 窗口分辨率（sdl/windowresolution）
};

/** @brief 一款已安装游戏的本地记录，对应 install.json 中的一个条目。 */
struct InstalledGame {
    QString identifier;      ///< 游戏标识
    QString dirName;         ///< 游戏安装目录下的 ASCII 子目录名
    QString rootRel;         ///< DOSBox 应挂载为 C: 的相对子目录（"." 表示 dirName 根目录）
    QString executable;      ///< 实际定位到的可执行文件名
    qint64 sizeBytes = 0;    ///< 安装后文件总字节数
    qint64 installedAt = 0;  ///< 安装时间戳（毫秒，Unix epoch）
    bool customConf = false; ///< 是否使用用户自定义 conf（为 true 时启动器不覆盖）
};
