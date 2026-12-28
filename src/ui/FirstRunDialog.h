#pragma once

#include <QDialog>
#include <QString>
#include <functional>

class QLabel;
class QProgressBar;
class QPushButton;

namespace MetadataFetcher {

// Downloads cache/games.json + cache/meta.json, validates both, then installs them into the cache dir.
// Blocks in a nested event loop; onProgress/onStage are called on the UI thread.
bool fetch(QString *err,
           std::function<void(qint64, qint64)> onProgress = {},
           std::function<void(const QString &)> onStage = {},
           bool allowMetaFailure = false,
           bool *metaMissing = nullptr);

// Validates a local games.json (and optional sibling meta.json) and copies it into the cache.
bool importLocal(const QString &gamesJsonPath, QString *err);

} // namespace MetadataFetcher

class FirstRunDialog : public QDialog {
    Q_OBJECT
public:
    explicit FirstRunDialog(QWidget *parent = nullptr);

    // Returns true when a valid metadata cache is available (loading it into MetadataStore).
    static bool ensureMetadata(QWidget *parent);

private slots:
    void startDownload();
    void importLocal();

private:
    QLabel *m_status = nullptr;
    QProgressBar *m_bar = nullptr;
    QPushButton *m_btnDownload = nullptr;
    QPushButton *m_btnImport = nullptr;
    QPushButton *m_btnQuit = nullptr;
    bool m_busy = false;
};
