#include "GameCardDelegate.h"
#include "Theme.h"
#include "../AppPaths.h"
#include "../CoverCache.h"
#include "../DownloadManager.h"
#include "../InstallStore.h"
#include "../MetadataStore.h"

#include <QPainter>
#include <QPainterPath>
#include <QApplication>

GameCardDelegate::GameCardDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QSize GameCardDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    Q_UNUSED(option);
    Q_UNUSED(index);
    return QSize(kItemW, kItemH);
}

void GameCardDelegate::paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const int gi = index.data(Qt::UserRole).toInt();
    const auto &games = MetadataStore::instance().games();
    if (gi < 0 || gi >= games.size()) return;
    const Game &g = games.at(gi);

    const bool installed = InstallStore::instance().isInstalled(g.identifier);
    const bool downloading = DownloadManager::instance().isDownloading(g.identifier);
    const bool hovered = option.state & QStyle::State_MouseOver;
    const bool selected = option.state & QStyle::State_Selected;

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRect card = option.rect.adjusted(5, 5, -5, -5);
    const QRectF cardF(card);
    QPainterPath clip;
    clip.addRoundedRect(cardF, 12, 12);

    const Theme::Palette pal = Theme::pal();

    // Card background
    QColor bg = installed ? pal.card : pal.cardUninstalled;
    if (hovered) bg = installed ? pal.cardHover : pal.cardUninstalledHover;
    QColor border = selected ? pal.accent : (hovered ? pal.borderHover : pal.border);
    p->setPen(Qt::NoPen);
    p->setBrush(bg);
    p->drawRoundedRect(cardF, 12, 12);

    // Cover area
    const QRect coverRect(card.left(), card.top(), card.width(), kCoverH);
    p->save();
    p->setClipPath(clip);
    const QPixmap pm = CoverCache::instance().coverPixmap(g, coverRect.size());
    p->drawPixmap(coverRect.topLeft(), pm);
    if (!installed) {
        // Greyed-out look for games that are not installed.
        p->fillRect(coverRect, pal.coverDim);
    }
    // subtle gradient at the cover bottom for text contrast
    QLinearGradient grad(0, coverRect.bottom() - 34, 0, coverRect.bottom());
    grad.setColorAt(0, QColor(0, 0, 0, 0));
    grad.setColorAt(1, pal.coverGradient);
    p->fillRect(QRect(coverRect.left(), coverRect.bottom() - 34, coverRect.width(), 34), grad);
    p->restore();

    // Status chip (top-right)
    {
        const QString chipText = installed ? QStringLiteral("已安装") : QStringLiteral("未安装");
        QFont cf = p->font();
        cf.setPixelSize(11);
        cf.setBold(true);
        p->setFont(cf);
        const QFontMetrics fm(cf);
        const int tw = fm.horizontalAdvance(chipText) + 14;
        const QRect chip(coverRect.right() - tw - 8, coverRect.top() + 8, tw, 20);
        QPainterPath cp;
        cp.addRoundedRect(QRectF(chip), 10, 10);
        p->setPen(Qt::NoPen);
        if (installed) p->setBrush(pal.chipInstalledBg);
        else p->setBrush(pal.chipUninstalledBg);
        p->drawPath(cp);
        p->setPen(installed ? pal.chipInstalledText : pal.chipUninstalledText);
        p->drawText(chip, Qt::AlignCenter, chipText);
    }

    // Pin badge (top-left of cover)
    if (AppSettings::instance().isPinned(g.identifier)) {
        const QString pinText = QStringLiteral("置顶");
        QFont pf = p->font();
        pf.setPixelSize(11);
        pf.setBold(true);
        p->setFont(pf);
        const QFontMetrics fm(pf);
        const int tw = fm.horizontalAdvance(pinText) + 14;
        const QRect chip(coverRect.left() + 8, coverRect.top() + 8, tw, 20);
        p->setPen(Qt::NoPen);
        p->setBrush(pal.pinBadgeBg);
        p->drawRoundedRect(QRectF(chip), 10, 10);
        p->setPen(pal.pinBadgeText);
        p->drawText(chip, Qt::AlignCenter, pinText);
    }

    // Type chip (bottom-left of cover)
    if (!g.type.isEmpty()) {
        const QString t = Game::typeLabel(g.type);
        QFont cf = p->font();
        cf.setPixelSize(11);
        cf.setBold(true);
        p->setFont(cf);
        const QFontMetrics fm(cf);
        const int tw = fm.horizontalAdvance(t) + 14;
        const QRect chip(coverRect.left() + 8, coverRect.bottom() - 26, tw, 19);
        p->setPen(Qt::NoPen);
        p->setBrush(pal.typeChipBg);
        p->drawRoundedRect(QRectF(chip), 9, 9);
        p->setPen(pal.typeChipText);
        p->drawText(chip, Qt::AlignCenter, t);
    }

    // Download progress overlay
    if (downloading) {
        const qint64 recv = DownloadManager::instance().received(g.identifier);
        const qint64 total = DownloadManager::instance().total(g.identifier);
        const QString stage = DownloadManager::instance().stage(g.identifier);
        p->fillRect(coverRect, pal.downloadOverlay);
        const QRect bar(coverRect.left() + 14, coverRect.center().y() - 12, coverRect.width() - 28, 10);
        p->setPen(Qt::NoPen);
        p->setBrush(pal.progressTrack);
        p->drawRoundedRect(QRectF(bar), 5, 5);
        double ratio = 0.0;
        if (total > 0) ratio = qBound(0.0, double(recv) / double(total), 1.0);
        if (ratio > 0) {
            p->setBrush(Theme::accent());
            p->drawRoundedRect(QRectF(bar.left(), bar.top(), int(bar.width() * ratio), bar.height()), 5, 5);
        }
        QFont f = p->font();
        f.setPixelSize(12);
        f.setBold(true);
        p->setFont(f);
        p->setPen(pal.downloadText);
        QString txt = stage;
        if (total > 0) txt = QStringLiteral("%1  %2%").arg(stage).arg(int(ratio * 100));
        p->drawText(QRect(coverRect.left() + 8, bar.bottom() + 6, coverRect.width() - 16, 22),
                    Qt::AlignHCenter | Qt::AlignVCenter, txt);
    }

    // Title (2 lines, elided)
    {
        QFont tf = p->font();
        tf.setPixelSize(13);
        tf.setBold(true);
        p->setFont(tf);
        const QFontMetrics fm(tf);
        const QRect tr(card.left() + 10, coverRect.bottom() + 9, card.width() - 20, 38);
        p->setPen(installed ? pal.text : pal.titleUninstalled);
        const QString el = fm.elidedText(g.displayName(), Qt::ElideRight, tr.width());
        p->drawText(tr, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, el);
    }

    // Meta row (year / size)
    {
        QFont mf = p->font();
        mf.setPixelSize(11);
        mf.setBold(false);
        p->setFont(mf);
        const QFontMetrics fm(mf);
        QStringList parts;
        if (g.year > 0) parts << QString::number(g.year);
        if (!g.sizeText().isEmpty()) parts << g.sizeText();
        const QRect mr(card.left() + 10, card.bottom() - 26, card.width() - 20, 18);
        p->setPen(installed ? Theme::muted() : Theme::dim());
        const QString txt = fm.elidedText(parts.join(QStringLiteral(" · ")), Qt::ElideRight, mr.width());
        p->drawText(mr, Qt::AlignLeft | Qt::AlignVCenter, txt);
    }

    // Border on top
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(border, selected ? 2.0 : 1.0));
    p->drawRoundedRect(cardF.adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);

    p->restore();
}
