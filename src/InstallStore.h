#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include "Models.h"

class InstallStore : public QObject {
    Q_OBJECT
public:
    static InstallStore &instance();

    void load();
    void save();

    bool isInstalled(const QString &identifier) const;
    InstalledGame info(const QString &identifier) const;
    int installedCount() const { return m_items.size(); }
    QList<InstalledGame> installedList() const { return m_items.values(); }

    // Directory on disk: <gamesDir>/<dirName>
    QString gameDir(const QString &identifier) const;
    // Directory DOSBox should mount as C: (<gameDir>/<rootRel>)
    QString gameRoot(const QString &identifier) const;

    void markInstalled(const InstalledGame &ig);
    void removeInstalled(const QString &identifier);
    void setCustomConf(const QString &identifier, bool custom);

    static QString asciiDirName(const QString &identifier);
    static QString sanitizeName(const QString &name);
    QString savesPath(const QString &identifier) const;

    // Records file manifest (size + mtime) right after install so later save detection works.
    void recordManifest(const QString &identifier);
    // Copies new/modified files from the game directory into <app>/saves/<游戏名>/.
    // Returns the number of files backed up.
    int backupSaves(const QString &identifier);

signals:
    void changed();

private:
    InstallStore() = default;
    QString manifestPath(const QString &identifier) const;
    QHash<QString, InstalledGame> m_items;
};
