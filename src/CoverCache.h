#pragma once

#include <QObject>
#include <QPixmap>
#include <QImage>
#include <QHash>
#include <QSet>
#include <QQueue>
#include <QStringList>
#include "Models.h"

class DownloadJob;

// Disk + memory cache for cover art. Covers are downloaded lazily from images.dos.lol
// (fallback: repo img dir through the GitHub accelerator) and validated by decoding.
class CoverCache : public QObject {
    Q_OBJECT
public:
    static CoverCache &instance();

    QString keyFor(const Game &g) const;
    QString filePath(const QString &key) const;

    // Returns cached pixmap scaled to fit inside `size` (aspect preserved, center cropped to fill).
    // If not cached, schedules a download (when network metadata is available) and returns a
    // generated placeholder.
    QPixmap coverPixmap(const Game &g, const QSize &size);
    // Full-size image for dialogs / icon conversion; null image when unavailable.
    QImage coverImage(const Game &g);

    bool isCached(const QString &key) const;
    bool isFailed(const QString &key) const;
    void request(const Game &g);
    void clearFailures();

signals:
    void coverReady(const QString &key);

private:
    CoverCache();
    QPixmap placeholder(const QString &name, const QSize &size);
    void processQueue();

    QHash<QString, QPixmap> m_pixCache;
    QHash<QString, QImage> m_imgCache;
    QHash<QString, Game> m_games;      // key -> game (for queued requests)
    QQueue<QString> m_queue;
    QSet<QString> m_queued;
    QSet<QString> m_inflight;
    QSet<QString> m_failed;
    QHash<DownloadJob *, QString> m_jobs;
    int m_active = 0;
    static constexpr int kMaxConcurrent = 4;
};
