#include "CoverCache.h"
#include "AppPaths.h"
#include "Net.h"
#include "MetadataStore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>

CoverCache &CoverCache::instance()
{
    static CoverCache s;
    return s;
}

CoverCache::CoverCache()
{
    connect(&MetadataStore::instance(), &MetadataStore::reloaded, this, [this]() {
        m_games.clear();
    });
}

QString CoverCache::keyFor(const Game &g) const
{
    if (!g.coverImage.isEmpty()) return g.coverImage;
    if (!g.coverFilename.isEmpty()) {
        const QString h = QString::fromLatin1(
            QCryptographicHash::hash(g.identifier.toUtf8(), QCryptographicHash::Md5).toHex().left(16));
        return QStringLiteral("repo_%1_%2").arg(h, g.coverFilename);
    }
    return QString();
}

QString CoverCache::filePath(const QString &key) const
{
    return AppPaths::coversDir() + QLatin1Char('/') + key;
}

bool CoverCache::isCached(const QString &key) const
{
    return !key.isEmpty() && QFileInfo::exists(filePath(key));
}

bool CoverCache::isFailed(const QString &key) const
{
    return m_failed.contains(key);
}

void CoverCache::clearFailures()
{
    m_failed.clear();
}

QPixmap CoverCache::placeholder(const QString &name, const QSize &size)
{
    const QString cacheKey = QStringLiteral("ph:%1:%2x%3").arg(name).arg(size.width()).arg(size.height());
    auto it = m_pixCache.constFind(cacheKey);
    if (it != m_pixCache.constEnd()) return it.value();

    QPixmap pm(size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const uint h = qHash(name);
    const QColor c1 = QColor::fromHsv(int(h % 360), 70, 90);
    const QColor c2 = QColor::fromHsv(int((h / 360) % 360), 90, 45);
    QLinearGradient grad(0, 0, size.width(), size.height());
    grad.setColorAt(0, c1);
    grad.setColorAt(1, c2);
    p.fillRect(QRect(QPoint(0, 0), size), grad);
    QFont f = p.font();
    f.setBold(true);
    f.setPixelSize(qMax(18, size.height() / 3));
    p.setFont(f);
    p.setPen(QColor(255, 255, 255, 190));
    const QString ch = name.isEmpty() ? QStringLiteral("?") : name.left(1);
    p.drawText(QRect(QPoint(0, 0), size), Qt::AlignCenter, ch);
    p.end();
    m_pixCache.insert(cacheKey, pm);
    return pm;
}

static QPixmap scaledCover(const QImage &src, const QSize &size)
{
    if (src.isNull()) return QPixmap();
    const QImage scaled = src.scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPixmap pm = QPixmap::fromImage(scaled);
    const int x = (pm.width() - size.width()) / 2;
    const int y = (pm.height() - size.height()) / 2;
    return pm.copy(x, y, size.width(), size.height());
}

QPixmap CoverCache::coverPixmap(const Game &g, const QSize &size)
{
    const QString key = keyFor(g);
    if (key.isEmpty()) return placeholder(g.displayName(), size);

    const QString cacheKey = QStringLiteral("%1:%2x%3").arg(key).arg(size.width()).arg(size.height());
    auto it = m_pixCache.constFind(cacheKey);
    if (it != m_pixCache.constEnd()) return it.value();

    if (isCached(key)) {
        QImage img(filePath(key));
        if (img.isNull()) {
            QFile::remove(filePath(key)); // corrupt cached cover
        } else {
            QPixmap pm = scaledCover(img, size);
            m_pixCache.insert(cacheKey, pm);
            return pm;
        }
    }
    if (!isFailed(key)) request(g);
    return placeholder(g.displayName(), size);
}

QImage CoverCache::coverImage(const Game &g)
{
    const QString key = keyFor(g);
    if (key.isEmpty()) return QImage();
    auto it = m_imgCache.constFind(key);
    if (it != m_imgCache.constEnd()) return it.value();
    if (!isCached(key)) { request(g); return QImage(); }
    QImage img(filePath(key));
    if (img.isNull()) { QFile::remove(filePath(key)); return QImage(); }
    m_imgCache.insert(key, img);
    return img;
}

void CoverCache::request(const Game &g)
{
    const QString key = keyFor(g);
    if (key.isEmpty() || isCached(key) || m_failed.contains(key) || m_queued.contains(key) || m_inflight.contains(key)) return;
    if (g.coverImage.isEmpty() && g.coverFilename.isEmpty()) return;
    if (g.coverImage.isEmpty() && !MetadataStore::instance().hasMeta()) return;
    m_games.insert(key, g);
    m_queued.insert(key);
    m_queue.enqueue(key);
    processQueue();
}

void CoverCache::processQueue()
{
    while (m_active < kMaxConcurrent && !m_queue.isEmpty()) {
        const QString key = m_queue.dequeue();
        m_queued.remove(key);
        if (isCached(key) || m_failed.contains(key)) {
            emit coverReady(key);
            continue;
        }
        if (m_inflight.contains(key)) continue;
        const Game g = m_games.value(key);
        QList<QUrl> urls;
        if (!g.coverImage.isEmpty()) urls += Urls::cover(g.coverImage);
        if (!g.coverFilename.isEmpty()) urls += Urls::coverFromRepo(g.identifier, g.coverFilename);
        if (urls.isEmpty()) { m_failed.insert(key); continue; }

        auto *job = new DownloadJob(this);
        m_jobs.insert(job, key);
        m_inflight.insert(key);
        ++m_active;
        connect(job, &DownloadJob::finished, this, [this, job, key](bool ok, const QString &err) {
            Q_UNUSED(err);
            m_jobs.remove(job);
            m_inflight.remove(key);
            --m_active;
            job->deleteLater();
            if (ok) {
                // Validate that the downloaded file really is a decodable image.
                QImageReader reader(filePath(key));
                reader.setDecideFormatFromContent(true);
                if (reader.canRead() && !reader.read().isNull()) {
                    emit coverReady(key);
                } else {
                    QFile::remove(filePath(key));
                    m_failed.insert(key);
                }
            } else {
                m_failed.insert(key);
            }
            processQueue();
        });
        job->start(urls, filePath(key));
    }
}
