#pragma once

#include "cards.hpp"
#include <QPixmap>
#include <QWidget>

class QPainter;

namespace relay {
QColor factionColor(int faction);
QPixmap cardArt(const Card &card);
QPixmap heroArt(int faction, bool boss = false);
QPixmap portrait(const QPixmap &source, QSize size, const QColor &edge);
void cover(QPainter &painter, const QRectF &bounds, const QPixmap &image);
QPixmap relayMark(int size);
QString handDescription(const Card &card, int character);

class CityBackdrop : public QWidget {
public:
    enum Scene { Menu, Title, Battle };
    explicit CityBackdrop(Scene scene = Menu);
protected:
    void paintEvent(QPaintEvent *) override;
private:
    Scene scene_;
    QPixmap city_;
};
}
