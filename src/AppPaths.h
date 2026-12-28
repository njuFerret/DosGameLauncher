#pragma once

#include <QString>
#include "Models.h"

class AppPaths {
public:
    static QString appDir();          // directory containing the exe
    static QString dataDir();         // <app>/data
    static QString settingsFile();    // <app>/data/settings.ini
    static QString cacheDir();        // configurable, default <app>/cache
    static QString coversDir();       // <cache>/covers
    static QString tmpDir();          // <cache>/tmp
    static QString zipsDir();         // <cache>/zips (kept game packages)
    static QString gamesDir();        // configurable, default <app>/games
    static QString savesDir();        // <app>/saves
    static QString dosboxDir();       // <app>/dosbox
    static QString confDir();         // <app>/data/confs
    static QString iconDir();         // <app>/data/icons
    static QString manifestDir();     // <app>/data/manifests
    static QString installFile();     // <app>/data/install.json
    static QString overridesFile();   // <app>/data/overrides.json
    static QString dosboxExe();       // configured path or <app>/dosbox/dosbox-x.exe
    static QString shortcutsDir();    // configurable, default Desktop

    static void ensureDir(const QString &path);
    static void ensureCoreDirs();
    static QString shortPath(const QString &path); // Windows 8.3 path when non-ASCII, else original

    // Display helper: paths inside the program directory are shown relative to it
    // (e.g. <app>/cache -> "cache", <app>/dosbox/dosbox-x.exe -> "dosbox\dosbox-x.exe");
    // paths elsewhere are shown as full native paths.
    static QString displayPath(const QString &absPath);
    // Resolves user input: relative input is interpreted relative to the program directory.
    static QString resolveInputPath(const QString &text);
};

class AppSettings {
public:
    static AppSettings &instance();

    QString cacheDir() const;
    void setCacheDir(const QString &v);

    QString gamesDir() const;
    void setGamesDir(const QString &v);

    QString shortcutsDir() const;
    void setShortcutsDir(const QString &v);

    QString dosboxPath() const;
    void setDosboxPath(const QString &v);

    DisplayOptions globalDisplay() const;
    void setGlobalDisplay(const DisplayOptions &o);

    bool keepGameZips() const;        // default true
    void setKeepGameZips(bool v);

    QString theme() const;            // "dark" (default) or "light"; stored in settings.ini [ui] theme
    void setTheme(const QString &v);

    // Games pinned to the top of the grid (identifiers, stored in settings.ini [pins]).
    QStringList pinnedGames() const;
    void setPinnedGames(const QStringList &ids);
    bool isPinned(const QString &identifier) const;
    void setPinned(const QString &identifier, bool pinned);

    void sync();

private:
    AppSettings();
    QString m_file;
};
