#pragma once

#include <QString>
#include <QStringList>
#include "Models.h"

/** @brief DOSBox-X 配置合成器：合并基线、bundle 配置与显示选项，并重写 autoexec。 */
namespace ConfigGenerator {

/** @brief 计算有效显示选项：全局设置叠加 data/overrides.json 中该游戏的覆盖项。 */
DisplayOptions optionsFor(const QString &identifier);
/** @brief 保存单游戏显示选项覆盖。 */
void saveOverride(const QString &identifier, const DisplayOptions &o);
/** @brief 清除单游戏显示选项覆盖。 */
void clearOverride(const QString &identifier);
/** @brief 是否存在单游戏显示选项覆盖。 */
bool hasOverride(const QString &identifier);

/** @brief 生成的配置文件路径：data/confs/`<ascii>`.conf。 */
QString confPath(const QString &identifier);
/** @brief 查找游戏包自带的 .jsdos/dosbox.conf，未找到返回空串。 */
QString bundleConfPath(const Game &g, const InstalledGame &ig);

/**
 * @brief 合成指定游戏的完整 DOSBox-X 配置文本。
 * @param g 游戏元数据。
 * @param ig 安装信息。
 * @param err 失败时输出错误。
 * @return 配置文本（UTF-8），失败返回空串。
 */
QString buildConf(const Game &g, const InstalledGame &ig, QString *err = nullptr);

/**
 * @brief 将合成后的配置写入 data/confs/`<ascii>`.conf。
 * @return 写入成功返回 true，IO 错误返回 false。
 */
bool writeConf(const Game &g, const InstalledGame &ig, QString *err = nullptr);

/** @brief 无 bundle autoexec 时生成默认 [autoexec] 命令列表（mount / imgmount / exe / exit）。 */
QStringList defaultAutoexec(const Game &g, const InstalledGame &ig);
/** @brief 重写 bundle autoexec 中的相对路径为 gameRoot 下的绝对路径，并确保末尾有 exit。 */
QStringList rewriteAutoexec(const QStringList &lines, const QString &gameRoot);

} // namespace ConfigGenerator
