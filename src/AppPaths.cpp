#include "AppPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <windows.h>

QString AppPaths::appDir()
{
    static QString dir = QCoreApplication::applicationDirPath();
    return dir;
}

QString AppPaths::dataDir() { return appDir() + QStringLiteral("/data"); }
QString AppPaths::settingsFile() { return dataDir() + QStringLiteral("/settings.ini"); }

QString AppPaths::cacheDir()
{
    QString p = AppSettings::instance().cacheDir();
    if (p.isEmpty()) p = appDir() + QStringLiteral("/cache");
    return QDir::cleanPath(p);
}

QString AppPaths::coversDir() { return cacheDir() + QStringLiteral("/covers"); }
QString AppPaths::tmpDir() { return cacheDir() + QStringLiteral("/tmp"); }
QString AppPaths::zipsDir() { return cacheDir() + QStringLiteral("/zips"); }

QString AppPaths::gamesDir()
{
    QString p = AppSettings::instance().gamesDir();
    if (p.isEmpty()) p = appDir() + QStringLiteral("/games");
    return QDir::cleanPath(p);
}

QString AppPaths::savesDir() { return appDir() + QStringLiteral("/saves"); }
QString AppPaths::dosboxDir() { return appDir() + QStringLiteral("/dosbox"); }
QString AppPaths::confDir() { return dataDir() + QStringLiteral("/confs"); }
QString AppPaths::iconDir() { return dataDir() + QStringLiteral("/icons"); }
QString AppPaths::manifestDir() { return dataDir() + QStringLiteral("/manifests"); }
QString AppPaths::installFile() { return dataDir() + QStringLiteral("/install.json"); }
QString AppPaths::overridesFile() { return dataDir() + QStringLiteral("/overrides.json"); }

QString AppPaths::dosboxExe()
{
    QString p = AppSettings::instance().dosboxPath();
    if (p.isEmpty()) p = dosboxDir() + QStringLiteral("/dosbox-x.exe");
    return QDir::cleanPath(p);
}

QString AppPaths::shortcutsDir()
{
    QString p = AppSettings::instance().shortcutsDir();
    if (p.isEmpty()) {
        p = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    }
    return QDir::cleanPath(p);
}

void AppPaths::ensureDir(const QString &path)
{
    if (!path.isEmpty()) QDir().mkpath(path);
}

void AppPaths::ensureCoreDirs()
{
    ensureDir(dataDir());
    ensureDir(cacheDir());
    ensureDir(coversDir());
    ensureDir(tmpDir());
    ensureDir(zipsDir());
    ensureDir(gamesDir());
    ensureDir(savesDir());
    ensureDir(confDir());
    ensureDir(iconDir());
    ensureDir(manifestDir());
}

QString AppPaths::shortPath(const QString &path)
{
    QString native = QDir::toNativeSeparators(path);
    bool ascii = true;
    for (QChar c : native) {
        if (c.unicode() > 127) { ascii = false; break; }
    }
    if (ascii) return native;
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetShortPathNameW(reinterpret_cast<const wchar_t *>(native.utf16()), buf, MAX_PATH * 4);
    if (n > 0 && n < MAX_PATH * 4) {
        QString s = QString::fromWCharArray(buf, int(n));
        bool ok = true;
        for (QChar c : s) {
            if (c.unicode() > 127) { ok = false; break; }
        }
        if (ok) return s;
    }
    return native;
}

QString AppPaths::displayPath(const QString &absPath)
{
    if (absPath.isEmpty()) return QString();
    const QString app = QDir::cleanPath(appDir());
    const QString p = QDir::cleanPath(QDir::isAbsolutePath(absPath) ? absPath : (app + QLatin1Char('/') + absPath));
    const QString nativeApp = QDir::toNativeSeparators(app);
    const QString nativeP = QDir::toNativeSeparators(p);
    if (nativeP.compare(nativeApp, Qt::CaseInsensitive) == 0) return QStringLiteral(".");
    if (nativeP.size() > nativeApp.size()
        && nativeP.left(nativeApp.size()).compare(nativeApp, Qt::CaseInsensitive) == 0
        && nativeP.at(nativeApp.size()) == QLatin1Char('\\')) {
        return nativeP.mid(nativeApp.size() + 1);
    }
    return nativeP;
}

QString AppPaths::resolveInputPath(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) return QString();
    if (QDir::isAbsolutePath(t)) return QDir::cleanPath(t);
    return QDir::cleanPath(appDir() + QLatin1Char('/') + t);
}

AppSettings &AppSettings::instance()
{
    static AppSettings s;
    return s;
}

AppSettings::AppSettings()
{
    QDir().mkpath(AppPaths::dataDir());
    m_file = AppPaths::settingsFile();
}

QString AppSettings::cacheDir() const
{
    QSettings st(m_file, QSettings::IniFormat);
    return st.value(QStringLiteral("paths/cache"), QString()).toString();
}

void AppSettings::setCacheDir(const QString &v)
{
    QSettings st(m_file, QSettings::IniFormat);
    st.setValue(QStringLiteral("paths/cache"), v);
}

QString AppSettings::gamesDir() const
{
    QSettings st(m_file, QSettings::IniFormat);
    return st.value(QStringLiteral("paths/games"), QString()).toString();
}

void AppSettings::setGamesDir(const QString &v)
{
    QSettings st(m_file, QSettings::IniFormat);
    st.setValue(QStringLiteral("paths/games"), v);
}

QString AppSettings::shortcutsDir() const
{
    QSettings st(m_file, QSettings::IniFormat);
    return st.value(QStringLiteral("paths/shortcuts"), QString()).toString();
}

void AppSettings::setShortcutsDir(const QString &v)
{
    QSettings st(m_file, QSettings::IniFormat);
    st.setValue(QStringLiteral("paths/shortcuts"), v);
}

QString AppSettings::dosboxPath() const
{
    QSettings st(m_file, QSettings::IniFormat);
    return st.value(QStringLiteral("paths/dosbox"), QString()).toString();
}

void AppSettings::setDosboxPath(const QString &v)
{
    QSettings st(m_file, QSettings::IniFormat);
    st.setValue(QStringLiteral("paths/dosbox"), v);
}

DisplayOptions AppSettings::globalDisplay() const
{
    QSettings st(m_file, QSettings::IniFormat);
    DisplayOptions o;
    o.fullscreen = st.value(QStringLiteral("display/fullscreen"), false).toBool();
    o.aspect = st.value(QStringLiteral("display/aspect"), true).toBool();
    o.autolock = st.value(QStringLiteral("display/autolock"), true).toBool();
    o.sound = st.value(QStringLiteral("display/sound"), true).toBool();
    o.cycles = st.value(QStringLiteral("display/cycles"), QStringLiteral("auto")).toString();
    o.memsize = st.value(QStringLiteral("display/memsize"), 0).toInt();
    o.windowResolution = st.value(QStringLiteral("display/windowResolution"), QStringLiteral("1024x768")).toString();
    return o;
}

void AppSettings::setGlobalDisplay(const DisplayOptions &o)
{
    QSettings st(m_file, QSettings::IniFormat);
    st.setValue(QStringLiteral("display/fullscreen"), o.fullscreen);
    st.setValue(QStringLiteral("display/aspect"), o.aspect);
    st.setValue(QStringLiteral("display/autolock"), o.autolock);
    st.setValue(QStringLiteral("display/sound"), o.sound);
    st.setValue(QStringLiteral("display/cycles"), o.cycles);
    st.setValue(QStringLiteral("display/memsize"), o.memsize);
    st.setValue(QStringLiteral("display/windowResolution"), o.windowResolution);
}

bool AppSettings::keepGameZips() const
{
    QSettings st(m_file, QSettings::IniFormat);
    return st.value(QStringLiteral("download/keepZips"), true).toBool();
}

void AppSettings::setKeepGameZips(bool v)
{
    QSettings st(m_file, QSettings::IniFormat);
    st.setValue(QStringLiteral("download/keepZips"), v);
}

QString AppSettings::theme() const
{
    QSettings st(m_file, QSettings::IniFormat);
    return st.value(QStringLiteral("ui/theme"), QStringLiteral("dark")).toString();
}

void AppSettings::setTheme(const QString &v)
{
    QSettings st(m_file, QSettings::IniFormat);
    if (v.isEmpty() || v.compare(QStringLiteral("dark"), Qt::CaseInsensitive) == 0) {
        st.remove(QStringLiteral("ui/theme"));   // default dark: keep ini clean
    } else {
        st.setValue(QStringLiteral("ui/theme"), v);
    }
}

QStringList AppSettings::pinnedGames() const
{
    QSettings st(m_file, QSettings::IniFormat);
    return st.value(QStringLiteral("pins/games")).toStringList();
}

void AppSettings::setPinnedGames(const QStringList &ids)
{
    QSettings st(m_file, QSettings::IniFormat);
    if (ids.isEmpty()) st.remove(QStringLiteral("pins/games"));
    else st.setValue(QStringLiteral("pins/games"), ids);
}

bool AppSettings::isPinned(const QString &identifier) const
{
    return pinnedGames().contains(identifier);
}

void AppSettings::setPinned(const QString &identifier, bool pinned)
{
    QStringList ids = pinnedGames();
    if (pinned) {
        if (!ids.contains(identifier)) ids.append(identifier);
    } else {
        ids.removeAll(identifier);
    }
    setPinnedGames(ids);
}

void AppSettings::sync()
{
    QSettings st(m_file, QSettings::IniFormat);
    st.sync();
}
