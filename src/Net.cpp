#include "Net.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>

namespace {
const char *kUserAgent = "DosGameLauncher/1.0 (Qt)";
const char *kGhProxy = "https://gh-proxy.org/";
}

DownloadJob::DownloadJob(QObject *parent)
    : QObject(parent)
{
    m_nam.setTransferTimeout(60000);
}

DownloadJob::~DownloadJob()
{
    cleanup();
}

void DownloadJob::start(const QList<QUrl> &urls, const QString &destFile)
{
    m_urls = urls;
    m_dest = destFile;
    m_part = destFile + QStringLiteral(".part");
    m_urlIndex = 0;
    m_aborted = false;
    m_running = true;
    m_lastError.clear();
    QDir().mkpath(QFileInfo(destFile).absolutePath());
    startNext();
}

void DownloadJob::startNext()
{
    if (m_aborted) return;
    if (m_file) { m_file->close(); delete m_file; m_file = nullptr; }
    if (m_reply) { m_reply->deleteLater(); m_reply = nullptr; }
    if (m_urlIndex >= m_urls.size()) {
        m_running = false;
        emit finished(false, m_lastError.isEmpty() ? QStringLiteral("下载失败") : m_lastError);
        return;
    }
    const QUrl url = m_urls.at(m_urlIndex++);
    QFile::remove(m_part);
    m_file = new QFile(m_part);
    if (!m_file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_lastError = QStringLiteral("无法写入文件：%1").arg(m_part);
        startNext();
        return;
    }
    m_received = 0;
    m_total = -1;
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setRawHeader("Accept", "*/*");
    m_reply = m_nam.get(req);
    connect(m_reply, &QNetworkReply::readyRead, this, &DownloadJob::onReadyRead);
    connect(m_reply, &QNetworkReply::finished, this, &DownloadJob::onFinished);
    connect(m_reply, &QNetworkReply::metaDataChanged, this, &DownloadJob::onMeta);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 r, qint64 t) {
        if (t > 0) m_total = t;
        if (r > m_received) m_received = r;
    });
}

void DownloadJob::onMeta()
{
    if (!m_reply) return;
    const QVariant cl = m_reply->header(QNetworkRequest::ContentLengthHeader);
    if (cl.isValid()) m_total = cl.toLongLong();
}

void DownloadJob::onReadyRead()
{
    if (!m_reply || !m_file) return;
    const QByteArray chunk = m_reply->readAll();
    if (chunk.isEmpty()) return;
    if (m_file->write(chunk) != chunk.size()) {
        m_lastError = QStringLiteral("写入下载文件失败（磁盘空间不足？）");
        abort();
        return;
    }
    m_received += chunk.size();
    emit progress(m_received, m_total);
}

void DownloadJob::onFinished()
{
    if (!m_reply) return;
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    const bool ok = (reply->error() == QNetworkReply::NoError);
    const QString netErr = reply->errorString();
    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (ok && reply->bytesAvailable() > 0 && m_file) {
        const QByteArray rest = reply->readAll();
        m_file->write(rest);
        m_received += rest.size();
    }
    reply->deleteLater();

    if (m_file) { m_file->flush(); m_file->close(); delete m_file; m_file = nullptr; }

    if (ok && http >= 200 && http < 300 && QFileInfo(m_part).size() > 0) {
        QFile::remove(m_dest);
        if (!QFile::rename(m_part, m_dest)) {
            m_lastError = QStringLiteral("无法保存下载文件：%1").arg(m_dest);
            startNext();
            return;
        }
        m_running = false;
        emit progress(m_received, m_total > 0 ? m_total : m_received);
        emit finished(true, QString());
    } else {
        m_lastError = ok ? QStringLiteral("服务器返回 HTTP %1").arg(http) : netErr;
        startNext(); // try next mirror
    }
}

void DownloadJob::abort()
{
    m_aborted = true;
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    cleanup();
    m_running = false;
    emit finished(false, QStringLiteral("已取消"));
}

void DownloadJob::fail(const QString &err)
{
    m_lastError = err;
    startNext();
}

void DownloadJob::cleanup()
{
    if (m_file) { m_file->close(); delete m_file; m_file = nullptr; }
    if (m_reply) { m_reply->disconnect(this); m_reply->abort(); m_reply->deleteLater(); m_reply = nullptr; }
    if (!m_part.isEmpty()) QFile::remove(m_part);
}

namespace Urls {

static QUrl proxied(const QString &original)
{
    return QUrl(QString::fromLatin1(kGhProxy) + original);
}

QList<QUrl> gamesJson()
{
    const QString direct = QStringLiteral("https://raw.githubusercontent.com/rwv/chinese-dos-games/master/games.json");
    return { proxied(direct), QUrl(direct) };
}

QList<QUrl> metaJson()
{
    return { QUrl(QStringLiteral("https://api.dos.lol/v1/games")),
             QUrl(QStringLiteral("https://api-workers.dos.lol/v1/games")) };
}

QList<QUrl> cover(const QString &image)
{
    return { QUrl(QStringLiteral("https://images.dos.lol/%1").arg(image)),
             QUrl(QStringLiteral("https://0.images.dos.lol/%1").arg(image)) };
}

QList<QUrl> coverFromRepo(const QString &identifier, const QString &coverFilename)
{
    const QString direct = QStringLiteral("https://raw.githubusercontent.com/rwv/chinese-dos-games/master/img/%1/%2")
                               .arg(QString::fromUtf8(QUrl::toPercentEncoding(identifier)), coverFilename);
    return { proxied(direct), QUrl(direct) };
}

QList<QUrl> gameZip(const QString &binaryJsDos)
{
    return { QUrl(QStringLiteral("https://binary.dos.lol/%1").arg(binaryJsDos)),
             QUrl(QStringLiteral("https://0.binary.dos.lol/%1").arg(binaryJsDos)),
             QUrl(QStringLiteral("https://1.binary.dos.lol/%1").arg(binaryJsDos)) };
}

QList<QUrl> dosboxX()
{
    const QString direct = QStringLiteral(
        "https://github.com/joncampbell123/dosbox-x/releases/download/dosbox-x-v2026.12.01/"
        "dosbox-x-mingw64-2026.12.01-portable.zip");
    return { proxied(direct), QUrl(direct) };
}

QString dosboxXSha256()
{
    return QStringLiteral("a4d49ae9807bd09e0672a1687c4291486f778a8f2330d25486e921dbbd79d87f");
}

qint64 dosboxXSize()
{
    return 46646768;
}

} // namespace Urls
