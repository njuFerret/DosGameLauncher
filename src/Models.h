#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <QHash>

struct Game {
    QString identifier;
    QString nameZh;
    QString nameHant;
    QString nameEn;
    QString executable;
    QString type;
    int year = 0;
    qint64 filesize = 0;
    QString coverFilename;   // from games.json (repo img dir)
    QString coverImage;      // from api.dos.lol (images.dos.lol/<hash>.webp)
    QString binaryJsDos;     // from api.dos.lol (binary.dos.lol/<hash>.zip)
    QString img;             // image file inside the bundle (iso/cue), from games.json
    QString cdrom;           // "no" or empty
    QString floppy;          // "a" / "b" / "no"
    QString description;     // zh-Hans
    QString keymaps;         // human readable control hints
    QStringList cheats;
    int order = 0;           // repo order
    QString pinyin;          // pinyin initials of display name

    QString displayName() const {
        return nameZh.isEmpty() ? identifier : nameZh;
    }
    QString sizeText() const {
        if (filesize <= 0) return QString();
        if (filesize >= 1024LL * 1024 * 1024)
            return QString::number(filesize / 1024.0 / 1024.0 / 1024.0, 'f', 2) + QStringLiteral(" GB");
        if (filesize >= 1024LL * 1024)
            return QString::number(filesize / 1024.0 / 1024.0, 'f', 1) + QStringLiteral(" MB");
        return QString::number(filesize / 1024.0, 'f', 0) + QStringLiteral(" KB");
    }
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

struct DisplayOptions {
    bool fullscreen = false;
    bool aspect = true;
    bool autolock = true;
    bool sound = true;
    QString cycles = QStringLiteral("auto");
    int memsize = 0;                 // 0 = keep bundle value / default 16
    QString windowResolution = QStringLiteral("1024x768");
};

struct InstalledGame {
    QString identifier;
    QString dirName;      // ASCII directory name under games dir
    QString rootRel;      // relative sub folder inside dirName ("." = root)
    QString executable;
    qint64 sizeBytes = 0;
    qint64 installedAt = 0;
    bool customConf = false;
};
