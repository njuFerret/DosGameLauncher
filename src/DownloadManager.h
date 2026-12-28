#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include <functional>
#include "Models.h"

class DownloadJob;

struct ExtractResult {
    bool ok = false;
    QString error;
    QString dirName;
    QString rootRel = QStringLiteral(".");
    QString executable;
    qint64 size = 0;
};

struct ImportZipResult {
    QStringList imported;    // identifiers of successfully imported games
    QStringList unmatched;   // zip file names that match no game
    QStringList duplicates;  // zip file names for games already handled in this run
    QStringList failed;      // "file：error"
    bool cancelled = false;
};

class DownloadManager : public QObject {
    Q_OBJECT
public:
    static DownloadManager &instance();

    bool isDownloading(const QString &identifier) const;
    qint64 received(const QString &identifier) const;
    qint64 total(const QString &identifier) const;
    QString stage(const QString &identifier) const;

    // Starts downloading + verifying + extracting a game package.
    void startGame(const Game &g);
    void cancelGame(const QString &identifier);

    // Verifies the zip (CRC over all entries), extracts to <gamesDir>/<asciiDir>, locates the
    // executable, records the file manifest and marks the game installed.
    // Thread-safe (does not touch shared UI state); call from a worker thread.
    static ExtractResult extractAndPrepare(const Game &g, const QString &zipPath);

    // Synchronous local zip import (validates + installs). Intended for UI with busy cursor.
    static bool installLocalZip(const Game &g, const QString &zipPath, QString *err);

    // Imports every *.zip in `dir` that can be matched to a game by its file name:
    // either <binary_jsdos> (the name used for downloaded/kept packages) or <identifier>.zip.
    // onProgress(fileName, index1Based, total) may return false to cancel between files.
    static ImportZipResult importZipDirectory(
        const QString &dir,
        const std::function<bool(const QString &, int, int)> &onProgress = {});

    static QString findExecutable(const QString &root, const QString &exeName, QString *rootRelOut = nullptr);

signals:
    void gameStarted(const QString &identifier);
    void gameProgress(const QString &identifier, qint64 recv, qint64 total);
    void gameStage(const QString &identifier, const QString &stage);
    void gameFinished(const QString &identifier, bool ok, const QString &error);

private:
    DownloadManager() = default;
    struct Task {
        Game game;
        DownloadJob *job = nullptr;
        qint64 recv = 0;
        qint64 total = -1;
        QString stage;
    };
    QHash<QString, Task> m_tasks;
};
