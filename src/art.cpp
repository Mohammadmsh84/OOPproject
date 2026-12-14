#include "art.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <algorithm>

namespace relay {
namespace {
QPixmap artwork(const QString &name)
{
    return QPixmap(":/art/" + name + ".jpg");
}

// Both sprite sheets contain four rows of five square portraits.
QPixmap atlasPortrait(int index)
{
    const QString key = QString("relay/face/%1").arg(index);
    QPixmap face;
    if (QPixmapCache::find(key, &face)) return face;
    static const std::array<QPixmap, 2> sheets{artwork("crew-a"), artwork("crew-b")};
    const auto &sheet = sheets.at(index / 20);
    if (sheet.isNull()) return {};
    const int width = sheet.width() / 5;
    const int height = sheet.height() / 4;
    face = sheet.copy((index % 5) * width + 4, (index % 20 / 5) * height + 4, width - 8, height - 8);
    QPixmapCache::insert(key, face);
    return face;
}
}

QColor factionColor(int faction)
{
    static const std::array<QColor, 4> colors{QColor("#ffc559"), QColor("#45f3ef"),
                                              QColor("#ff546f"), QColor("#c390ff")};
    return colors.at(faction);
}

QPixmap cardArt(const Card &card)
{
    // Older saves store one of six artwork slots per card. The default slots
    // retain an individual portrait even if an administrator renames the card.
    if (card.id >= 1 && card.id <= 24 && card.art == (card.id - 1) % 6)
        return atlasPortrait(card.id - 1);
    if (card.id >= 101 && card.id <= 110 && card.art == (card.id - 101) % 6)
        return atlasPortrait(24 + card.id - 101);
    return atlasPortrait(6 * card.faction + card.art);
}

QPixmap heroArt(int faction, bool boss)
{
    return atlasPortrait(boss ? 34 : 35 + faction);
}

void cover(QPainter &painter, const QRectF &bounds, const QPixmap &image)
{
    if (image.isNull() || bounds.isEmpty()) return;
    const double scale = std::min(image.width() / bounds.width(), image.height() / bounds.height());
    QRectF crop(QPointF(), bounds.size() * scale);
    crop.moveCenter(QPointF(image.width() * 0.5, image.height() * 0.5));
    painter.drawPixmap(bounds, image, crop);
}

QPixmap portrait(const QPixmap &source, QSize size, const QColor &edge)
{
    QPixmap image(size);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const QRectF bounds = QRectF(image.rect()).adjusted(1, 1, -1, -1);
    QPainterPath frame;
    frame.addRoundedRect(bounds, 7, 7);
    p.setClipPath(frame);
    cover(p, bounds, source);
    p.setClipping(false);
    p.setPen(QPen(edge, 1.6));
    p.drawPath(frame);
    return image;
}

QPixmap relayMark(int size)
{
    QPixmap mark(size, size);
    mark.fill(Qt::transparent);
    QPainter p(&mark);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 48., size / 48.);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#42f7ea"));
    p.drawPolygon(QPolygonF{{3, 35}, {17, 7}, {45, 7}, {40, 16}, {23, 16}, {13, 35}});
    p.setBrush(QColor("#ff4da6"));
    p.drawPolygon(QPolygonF{{17, 41}, {27, 21}, {41, 21}, {36, 30}, {32, 30}, {27, 41}});
    return mark;
}

QString handDescription(const Card &card, int character)
{
    if (card.effect == Effect::Strike) {
        const bool bonus = card.faction == character;
        return QString("Power %1   /   %2 DMG%3   /   %4 %5. Stronger blocks break weaker ones. Ties break both.")
            .arg(card.power).arg(card.damage + (bonus ? 4 : 0)).arg(bonus ? " (includes +4 affinity)" : "")
            .arg(card.length).arg(card.length == 1 ? "block" : "blocks");
    }
    if (card.effect == Effect::Boost)
        return "Give one random surviving allied card +8 power. An attack also gains +5 damage.";
    if (card.effect == Effect::Weaken)
        return "Reduce one enemy hand card's damage by 7 and another's power by 10. Values stop at zero.";
    if (card.effect == Effect::Heal)
        return QString("Restore %1 HP across %2 block(s) on the timeline, up to maximum HP. Survives clashes.")
            .arg(card.damage).arg(card.length);
    return cardText(card).section('\n', 1);
}

CityBackdrop::CityBackdrop(Scene scene) : scene_(scene)
{
    static const auto city = artwork("skyline");
    city_ = city;
}

void CityBackdrop::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF bounds(rect());
    painter.fillRect(rect(), QColor("#090a18"));
    if (city_.isNull()) return;
    if (scene_ == Title) {
        // Keep the courier near the right edge on narrow screens.
        const qreal scale = qMax(width() / qreal(city_.width()), height() / qreal(city_.height()));
        QSizeF size = city_.size() * scale;
        painter.drawPixmap(QRectF(width() - size.width(), (height() - size.height()) / 2, size.width(), size.height()),
                           city_, QRectF(city_.rect()));
        QLinearGradient shade(0, 0, width() * .76, 0);
        shade.setColorAt(0, QColor(6, 8, 24, 240));
        shade.setColorAt(.46, QColor(9, 9, 25, 197));
        shade.setColorAt(1, QColor(8, 11, 25, 0));
        painter.fillRect(rect(), shade);
    } else {
        const bool plum = property("plum").toBool();
        painter.setOpacity(scene_ == Battle ? 0.15 : 0.25);
        cover(painter, bounds, city_);
        painter.setOpacity(1);
        QLinearGradient shade(0, 0, width(), height());
        shade.setColorAt(0, plum ? QColor(50, 9, 48, 188) : QColor(6, 14, 33, 212));
        shade.setColorAt(1, QColor(12, 9, 27, 90));
        painter.fillRect(rect(), shade);
    }
}
}
