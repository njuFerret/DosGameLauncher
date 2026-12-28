#include "InstallStore.h"
#include "AppPaths.h"
#include "MetadataStore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>

InstallStore &InstallStore::instance()
{
    static InstallStore s;
    return s;
}

QString InstallStore::asciiDirName(const QString &identifier)
{
    const QByteArray h = QCryptographicHash::hash(identifier.toUtf8(), QCryptographicHash::Md5).toHex();
    return QStringLiteral("g") + QString::fromLatin1(h.left(10));
}

QString InstallStore::sanitizeName(const QString &name)
{
    QString s = name;
    static const QString bad = QStringLiteral("<>:\"/\\|?*");
    for (QChar &c : s) {
        if (bad.contains(c) || c.unicode() < 32) c = '_';
    }
    while (s.endsWith('.') || s.endsWith(' ')) s.chop(1);
    if (s.isEmpty()) s = QStringLiteral("game");
    return s;
}

void InstallStore::load()
{
    m_items.clear();
    QFile f(AppPaths::installFile());
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        InstalledGame ig;
        ig.identifier = it.key();
        ig.dirName = o.value(QStringLiteral("dirName")).toString();
        ig.rootRel = o.value(QStringLiteral("rootRel")).toString(QStringLiteral("."));
        ig.executable = o.value(QStringLiteral("executable")).toString();
        ig.sizeBytes = static_cast<qint64>(o.value(QStringLiteral("sizeBytes")).toDouble());
        ig.installedAt = static_cast<qint64>(o.value(QStringLiteral("installedAt")).toDouble());
        ig.customConf = o.value(QStringLiteral("customConf")).toBool();
        if (ig.dirName.isEmpty()) ig.dirName = asciiDirName(ig.identifier);
        // Drop entries whose directory vanished on disk.
        if (!QDir(gameDir(ig.identifier)).exists()) continue;
        m_items.insert(ig.identifier, ig);
    }
    emit changed();
}

void InstallStore::save()
{
    QJsonObject root;
    for (auto it = m_items.begin(); it != m_items.end(); ++it) {
        const InstalledGame &ig = it.value();
        QJsonObject o;
        o.insert(QStringLiteral("dirName"), ig.dirName);
        o.insert(QStringLiteral("rootRel"), ig.rootRel);
        o.insert(QStringLiteral("executable"), ig.executable);
        o.insert(QStringLiteral("sizeBytes"), double(ig.sizeBytes));
        o.insert(QStringLiteral("installedAt"), double(ig.installedAt));
        o.insert(QStringLiteral("customConf"), ig.customConf);
        root.insert(ig.identifier, o);
    }
    QDir().mkpath(AppPaths::dataDir());
    QFile f(AppPaths::installFile());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        f.close();
    }
}

bool InstallStore::isInstalled(const QString &identifier) const
{
    return m_items.contains(identifier);
}

InstalledGame InstallStore::info(const QString &identifier) const
{
    return m_items.value(identifier);
}

QString InstallStore::gameDir(const QString &identifier) const
{
    const QString dirName = m_items.contains(identifier) ? m_items.value(identifier).dirName
                                                         : asciiDirName(identifier);
    return AppPaths::gamesDir() + QLatin1Char('/') + dirName;
}

QString InstallStore::gameRoot(const QString &identifier) const
{
    const InstalledGame ig = m_items.value(identifier);
    const QString base = gameDir(identifier);
    if (ig.rootRel.isEmpty() || ig.rootRel == QStringLiteral(".")) return base;
    return base + QLatin1Char('/') + ig.rootRel;
}

void InstallStore::markInstalled(const InstalledGame &ig)
{
    m_items.insert(ig.identifier, ig);
    save();
    emit changed();
}

void InstallStore::removeInstalled(const QString &identifier)
{
    m_items.remove(identifier);
    QFile::remove(manifestPath(identifier));
    save();
    emit changed();
}

void InstallStore::setCustomConf(const QString &identifier, bool custom)
{
    if (!m_items.contains(identifier)) return;
    m_items[identifier].customConf = custom;
    save();
}

QString InstallStore::savesPath(const QString &identifier) const
{
    return AppPaths::savesDir() + QLatin1Char('/') + sanitizeName(identifier);
}

QString InstallStore::manifestPath(const QString &identifier) const
{
    return AppPaths::manifestDir() + QLatin1Char('/') + asciiDirName(identifier) + QStringLiteral(".json");
}

void InstallStore::recordManifest(const QString &identifier)
{
    const QString root = gameRoot(identifier);
    QJsonObject manifest;
    QDirIterator it(root, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString rel = QDir(root).relativeFilePath(path);
        if (rel.startsWith(QStringLiteral(".jsdos/")) || rel == QStringLiteral(".jsdos")) continue;
        const QFileInfo fi(path);
        QJsonArray arr;
        arr.append(double(fi.size()));
        arr.append(double(fi.lastModified().toMSecsSinceEpoch()));
        manifest.insert(rel, arr);
    }
    QDir().mkpath(AppPaths::manifestDir());
    QFile f(manifestPath(identifier));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(manifest).toJson(QJsonDocument::Compact));
        f.close();
    }
}

int InstallStore::backupSaves(const QString &identifier)
{
    if (!isInstalled(identifier)) return 0;
    const QString root = gameRoot(identifier);
    if (!QDir(root).exists()) return 0;

    QJsonObject manifest;
    QFile mf(manifestPath(identifier));
    if (mf.exists() && mf.open(QIODevice::ReadOnly)) {
        manifest = QJsonDocument::fromJson(mf.readAll()).object();
        mf.close();
    }

    const QString destRoot = savesPath(identifier);
    int copied = 0;
    QDirIterator it(root, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString rel = QDir(root).relativeFilePath(path);
        if (rel.startsWith(QStringLiteral(".jsdos/")) || rel == QStringLiteral(".jsdos")) continue;
        const QFileInfo fi(path);
        const double sz = double(fi.size());
        const double mt = double(fi.lastModified().toMSecsSinceEpoch());
        bool changedFile = true;
        if (manifest.contains(rel)) {
            const QJsonArray arr = manifest.value(rel).toArray();
            if (arr.size() == 2 && arr.at(0).toDouble() == sz && arr.at(1).toDouble() == mt)
                changedFile = false;
        }
        if (!changedFile) continue;
        const QString dest = destRoot + QLatin1Char('/') + rel;
        QDir().mkpath(QFileInfo(dest).absolutePath());
        QFile::remove(dest);
        if (QFile::copy(path, dest)) ++copied;
    }
    return copied;
}
