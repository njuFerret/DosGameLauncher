#pragma once

#include <QString>
#include "Models.h"

class ShortcutManager {
public:
    // Creates <targetDir>/<游戏名>.lnk pointing to this exe with "--launch <identifier>".
    // The icon is generated from the cover art (or a placeholder tile) as a multi-size .ico.
    static bool createShortcut(const Game &g, const QString &targetDir, QString *err = nullptr,
                               QString *lnkPathOut = nullptr);

    // Generates data/icons/<ascii>.ico from the cover (256/64/48/32/16 px, PNG encoded entries).
    static QString ensureIcon(const Game &g);

    static QString lnkFileName(const Game &g);
};
