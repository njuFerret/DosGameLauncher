#pragma once

#include <QObject>
#include <QUrl>
#include <QList>
#include <QString>
#include <QNetworkAccessManager>

class QNetworkReply;
class QFile;

// Downloads a single URL (with fallback URLs) to a local file, reporting progress.
// Writes to <dest>.part first and renames on success so partial files never look complete.
class DownloadJob : public QObject {
    Q_OBJECT
public:
    explicit DownloadJob(QObject *parent = nullptr);
    ~DownloadJob() override;

    void start(const QList<QUrl> &urls, const QString &destFile);
    void abort();
    bool isRunning() const { return m_running; }

signals:
    void progress(qint64 received, qint64 total);
    void finished(bool ok, const QString &error);

private slots:
    void onReadyRead();
    void onFinished();
    void onMeta();

private:
    void startNext();
    void fail(const QString &err);
    void cleanup();

    QNetworkAccessManager m_nam;
    QNetworkReply *m_reply = nullptr;
    QFile *m_file = nullptr;
    QList<QUrl> m_urls;
    int m_urlIndex = 0;
    QString m_dest;
    QString m_part;
    bool m_running = false;
    bool m_aborted = false;
    qint64 m_received = 0;
    qint64 m_total = -1;
    QString m_lastError;
};

// URL builders (primary uses a GitHub accelerator, fallbacks are direct).
namespace Urls {
QList<QUrl> gamesJson();
QList<QUrl> metaJson();
QList<QUrl> cover(const QString &image);
QList<QUrl> coverFromRepo(const QString &identifier, const QString &coverFilename);
QList<QUrl> gameZip(const QString &binaryJsDos);
QList<QUrl> dosboxX();
QString dosboxXSha256();
qint64 dosboxXSize();
}
