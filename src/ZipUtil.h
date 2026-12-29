#pragma once

#include <QString>
#include <QStringList>

/** @brief miniz 的 zip 读取/校验/解压封装，全程支持 Unicode 路径并防范路径穿越。 */
namespace ZipUtil {

/**
 * @brief 全包校验：解析中央目录并解压校验每个条目的 CRC32。
 * @param zipPath zip 路径。
 * @param err 输出错误。
 * @param entryCount 输出条目数。
 * @return 结构完整且所有条目 CRC 通过时为 true。
 */
bool verifyArchive(const QString &zipPath, QString *err = nullptr, int *entryCount = nullptr);

/**
 * @brief 将全部条目解压到 destDir，解压过程中逐条校验 CRC32。
 * @return 成功解压的文件数，失败返回 -1。
 */
int extractAll(const QString &zipPath, const QString &destDir, QString *err = nullptr);

/**
 * @brief 仅解压 prefix 前缀下的条目到 destDir，并剥离该前缀。
 * @details 用于从 DOSBox-X 便携包中提取 mingw-build/mingw-sdl2/ 等子目录。
 * @return 成功解压的文件数，失败返回 -1。
 */
int extractSubdir(const QString &zipPath, const QString &prefix, const QString &destDir, QString *err = nullptr);

/** @brief 列出 zip 内所有条目的文件名。 */
QStringList listEntries(const QString &zipPath);

} // namespace ZipUtil
