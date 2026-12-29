#include "ShortcutManager.h"
#include "AppPaths.h"
#include "CoverCache.h"
#include "InstallStore.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QLinearGradient>
#include <QDataStream>

#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <shlwapi.h>

namespace {

/** @brief 将 QImage 编码为 PNG 字节数组。 */
QByteArray encodePng(const QImage &img)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return bytes;
}

/**
 * @brief 写出包含 PNG 压缩条目的多尺寸 ICO（Windows Vista 起支持）。
 * @param path 目标 .ico 路径；images 各尺寸图像。
 * @return 写入成功返回 true。
 */
bool writeIco(const QString &path, const QList<QImage> &images)
{
    struct Entry {
        QByteArray png;
        int w, h;
    };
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

    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const qint64 n = f.write(out);
    f.close();
    return n == out.size();
}

/** @brief 由游戏名哈希生成 256x256 渐变圆角占位图标，中心绘制名称首字。 */
QImage placeholderIcon(const QString &name)
{
    QImage img(256, 256, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    const uint h = qHash(name);
    QLinearGradient grad(0, 0, 256, 256);
    grad.setColorAt(0, QColor::fromHsv(int(h % 360), 160, 150));
    grad.setColorAt(1, QColor::fromHsv(int((h / 360) % 360), 180, 70));
    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawRoundedRect(QRect(8, 8, 240, 240), 44, 44);
    QFont f = p.font();
    f.setBold(true);
    f.setPixelSize(120);
    p.setFont(f);
    p.setPen(QColor(255, 255, 255, 235));
    p.drawText(QRect(0, 0, 256, 256), Qt::AlignCenter, name.isEmpty() ? QStringLiteral("?") : name.left(1));
    p.end();
    return img;
}

} // namespace

QString ShortcutManager::ensureIcon(const Game &g)
{
    const QString path = AppPaths::iconDir() + QLatin1Char('/') + InstallStore::asciiDirName(g.identifier) + QStringLiteral(".ico");
    if (QFileInfo::exists(path) && QFileInfo(path).size() > 100) return path;

    QImage src = CoverCache::instance().coverImage(g);
    if (src.isNull()) src = placeholderIcon(g.displayName());

    // Square crop then resize to each ICO size.
    const int side = qMin(src.width(), src.height());
    QImage sq = src.copy((src.width() - side) / 2, (src.height() - side) / 2, side, side);
    QList<QImage> imgs;
    for (int s : {256, 64, 48, 32, 16}) {
        imgs.append(sq.scaled(s, s, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    if (!writeIco(path, imgs)) return QString();
    return path;
}

QString ShortcutManager::lnkFileName(const Game &g)
{
    return InstallStore::sanitizeName(g.displayName()) + QStringLiteral(".lnk");
}

bool ShortcutManager::createShortcut(const Game &g, const QString &targetDir, QString *err, QString *lnkPathOut)
{
    if (targetDir.isEmpty()) {
        if (err) *err = QStringLiteral("快捷方式目录为空");
        return false;
    }
    QDir().mkpath(targetDir);
    const QString icon = ensureIcon(g);
    const QString lnkPath = targetDir + QLatin1Char('/') + lnkFileName(g);
    const QString exe = QCoreApplication::applicationFilePath();
    const QString args = QStringLiteral("--launch \"%1\"").arg(g.identifier);

    IShellLinkW *link = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                  reinterpret_cast<void **>(&link));
    if (FAILED(hr) || !link) {
        if (err) *err = QStringLiteral("无法创建快捷方式对象（0x%1）").arg(quint32(hr), 8, 16, QLatin1Char('0'));
        return false;
    }
    link->SetPath(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(exe).utf16()));
    link->SetArguments(reinterpret_cast<const wchar_t *>(args.utf16()));
    link->SetWorkingDirectory(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(AppPaths::appDir()).utf16()));
    const QString desc = QStringLiteral("启动中文 DOS 游戏：%1").arg(g.displayName());
    link->SetDescription(reinterpret_cast<const wchar_t *>(desc.utf16()));
    if (!icon.isEmpty()) {
        link->SetIconLocation(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(icon).utf16()), 0);
    }
    IPersistFile *pf = nullptr;
    hr = link->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&pf));
    if (FAILED(hr) || !pf) {
        link->Release();
        if (err) *err = QStringLiteral("无法写入快捷方式");
        return false;
    }
    const QString nativeLnk = QDir::toNativeSeparators(lnkPath);
    hr = pf->Save(reinterpret_cast<const wchar_t *>(nativeLnk.utf16()), TRUE);
    pf->Release();
    link->Release();
    if (FAILED(hr)) {
        if (err) *err = QStringLiteral("保存快捷方式失败：%1").arg(lnkPath);
        return false;
    }
    if (lnkPathOut) *lnkPathOut = lnkPath;
    return true;
}
