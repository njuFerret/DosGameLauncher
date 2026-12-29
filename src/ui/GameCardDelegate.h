#pragma once

#include <QStyledItemDelegate>
#include <QSize>

/** @brief 游戏卡片自绘委托：绘制封面、标题、状态芯片、置顶角标与下载进度覆盖层。 */
class GameCardDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit GameCardDelegate(QObject *parent = nullptr);

    static constexpr int kItemW = 186;  ///< 卡片宽度
    static constexpr int kItemH = 250;  ///< 卡片高度
    static constexpr int kCoverH = 132; ///< 封面区域高度

    /** @brief 自绘单个游戏卡片，颜色取自 Theme::pal()。 */
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    /** @brief 返回卡片尺寸提示。 */
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};
