// Generates assets/app.ico (multi-size PNG-compressed ICO) from assets/app_icon.svg.
// Build: see tools/gen_icon_build.bat
#include <QGuiApplication>
#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QDebug>

static QByteArray encodePng(const QImage &img)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return bytes;
}

static bool writeIco(const QString &path, const QList<QImage> &images)
{
    struct Entry { QByteArray png; int w, h; };
    QList<Entry> entries;
    for (const QImage &src : images) {
        if (src.isNull()) continue;
        QImage img = src.convertToFormat(QImage::Format_ARGB32);
        Entry e;
        e.w = img.width();
        e.h = img.height();
        e.png = encodePng(img);
        if (!e.png.isEmpty()) entries.append(e);
    }
    if (entries.isEmpty()) return false;

    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds.setByteOrder(QDataStream::LittleEndian);
    ds << quint16(0) << quint16(1) << quint16(entries.size());
    quint32 offset = 6 + 16 * quint32(entries.size());
    for (const Entry &e : entries) {
        ds << quint8(e.w >= 256 ? 0 : e.w);
        ds << quint8(e.h >= 256 ? 0 : e.h);
        ds << quint8(0) << quint8(0);
        ds << quint16(1) << quint16(32);
        ds << quint32(e.png.size());
        ds << offset;
        offset += quint32(e.png.size());
    }
    for (const Entry &e : entries) ds.writeRawData(e.png.constData(), e.png.size());

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(out) == out.size();
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    const QString svgPath = QStringLiteral("assets/app_icon.svg");
    const QString icoPath = QStringLiteral("assets/app.ico");
    QSvgRenderer renderer(svgPath);
    if (!renderer.isValid()) {
        qCritical() << "failed to load SVG:" << svgPath;
        return 1;
    }
    const QList<int> sizes = {16, 32, 48, 64, 128, 256};
    QList<QImage> imgs;
    for (int s : sizes) {
        QImage img(s, s, QImage::Format_ARGB32);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        renderer.render(&p, QRectF(0, 0, s, s));
        p.end();
        imgs << img;
    }
    if (!writeIco(icoPath, imgs)) {
        qCritical() << "failed to write ICO:" << icoPath;
        return 1;
    }
    qInfo() << "wrote" << icoPath << "with" << imgs.size() << "sizes";
    return 0;
}
