#pragma once

#include <QObject>
#include <QString>
#include <functional>

class QWidget;
class QProcess;

class DosBoxManager : public QObject {
    Q_OBJECT
public:
    static DosBoxManager &instance();

    bool isInstalled() const;
    QString exePath() const;
    QString dosboxDir() const;

    // Downloads DOSBox-X portable into <app>/dosbox when missing.
    // Blocks (nested event loop) while showing a progress dialog.
    bool ensureInstalled(QWidget *parent);

    // Headless variant used by --selftest. Returns false with err on failure.
    bool downloadAndInstall(QString *err,
                            std::function<void(qint64, qint64)> onProgress = {},
                            std::function<void(const QString &)> onStage = {});

    // Verifies (size + sha256 + zip CRC) and extracts the DOSBox-X portable archive.
    static bool verifyAndExtract(const QString &zipPath, QString *err);

    // Prepares the per-game conf (unless the user customised it) and starts DOSBox-X.
    // Returns the running process (caller takes ownership) or nullptr with err set.
    QProcess *launch(const QString &identifier, QString *err);

signals:
    void installed();

private:
    DosBoxManager() = default;
    QProcess *startDosbox(const QString &confPath, QString *err);
};
