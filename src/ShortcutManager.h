#pragma once

#include <QString>
#include "Models.h"

/** @brief 桌面快捷方式（.lnk）与多尺寸 PNG-ICO 图标生成。 */
class ShortcutManager {
public:
    /**
     * @brief 在 targetDir 下创建 `<游戏名>`.lnk，指向本程序并附 "--launch <identifier>"。
     * @details 图标来自封面图（无封面则用渐变占位块）生成的多尺寸 .ico。
     * @param g 游戏元数据。
     * @param targetDir 快捷方式目录。
     * @param err 输出错误。
     * @param lnkPathOut 输出生成的 .lnk 路径。
     * @return 创建成功返回 true。
     */
    static bool createShortcut(const Game &g, const QString &targetDir, QString *err = nullptr,
                               QString *lnkPathOut = nullptr);

    /** @brief 生成 data/icons/`<ascii>`.ico（256/64/48/32/16 像素 PNG 条目）并返回路径。 */
    static QString ensureIcon(const Game &g);

    /** @brief 返回快捷方式文件名：<sanitizeName(游戏名)>.lnk。 */
    static QString lnkFileName(const Game &g);
};
