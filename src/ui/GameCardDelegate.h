#pragma once

#include <QStyledItemDelegate>
#include <QSize>

class GameCardDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit GameCardDelegate(QObject *parent = nullptr);

    static constexpr int kItemW = 186;
    static constexpr int kItemH = 250;
    static constexpr int kCoverH = 132;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};
