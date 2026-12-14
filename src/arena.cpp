#include "arena.hpp"

#include <QApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QShortcut>
#include <QStyle>

namespace relay {
namespace {
const auto cardMime = "application/x-circuit-relay-card";

class HandButton : public QPushButton {
public:
    explicit HandButton(int index, bool draggable) : index_(index), draggable_(draggable) {}
protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        origin_ = e->position().toPoint();
        QPushButton::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!draggable_ || !(e->buttons() & Qt::LeftButton) ||
            (e->position().toPoint() - origin_).manhattanLength() < QApplication::startDragDistance()) return;
        auto *payload = new QMimeData;
        payload->setData(cardMime, QByteArray::number(index_));
        QDrag drag(this);
        drag.setMimeData(payload);
        drag.setPixmap(grab().scaled(110, 75, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        setDown(false);
        drag.exec(Qt::CopyAction);
    }
private:
    int index_;
    bool draggable_;
    QPoint origin_;
};

class LaneCell : public QPushButton {
public:
    explicit LaneCell(std::function<void(int)> drop) : drop_(std::move(drop)) { setAcceptDrops(true); }
protected:
    void dragEnterEvent(QDragEnterEvent *e) override
    {
        if (e->mimeData()->hasFormat(cardMime)) e->acceptProposedAction();
    }
    void dropEvent(QDropEvent *e) override
    {
        bool ok = false;
        const int index = e->mimeData()->data(cardMime).toInt(&ok);
        if (!ok) return;
        e->acceptProposedAction();
        drop_(index);
    }
private:
    std::function<void(int)> drop_;
};

void clearCards(QHBoxLayout *layout)
{
    while (auto *item = layout->takeAt(0)) {
        if (auto *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
}
}

QColor factionColor(int faction)
{
    static const std::array<QColor, 4> colors{QColor("#f5b96e"), QColor("#61e3de"), QColor("#f18e9f"), QColor("#a6afff")};
    return colors.at(faction);
}

QPixmap cardArt(int motif, int faction, QSize size)
{
    QPixmap art(size);
    art.fill(Qt::transparent);
    QPainter p(&art);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(size.width() / 2., size.height() / 2.);
    const qreal unit = qMin(size.width(), size.height()) / 100.;
    p.scale(unit, unit);
    const QColor accent = factionColor(faction);
    QColor glow = accent;
    glow.setAlpha(40);
    p.setPen(QPen(accent.darker(165), 1.0));
    p.setBrush(glow);
    p.drawRoundedRect(QRectF(-41, -41, 82, 82), 15, 15);
    p.setPen(QPen(accent, 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    switch (motif) {
    case 0:
        p.drawPolygon(QPolygonF{{0, -28}, {29, 0}, {0, 28}, {-29, 0}});
        p.drawEllipse(QPointF(0, 0), 11, 11);
        break;
    case 1:
        for (int i = -1; i < 2; ++i) p.drawLine(QPointF(-25, 16 + i * 12), QPointF(25, -16 + i * 12));
        break;
    case 2:
        p.drawPolygon(QPolygonF{{0, -29}, {28, -10}, {19, 20}, {0, 29}, {-19, 20}, {-28, -10}});
        p.drawLine(QPointF(-13, 0), QPointF(13, 0));
        break;
    case 3:
        p.drawEllipse(QPointF(0, 0), 25, 25);
        p.drawLine(QPointF(-19, 19), QPointF(19, -19));
        p.drawLine(QPointF(-22, -9), QPointF(22, 9));
        break;
    case 4:
        p.drawPolyline(QPolygonF{{-30, 21}, {-13, -17}, {0, 9}, {13, -20}, {30, 21}});
        p.drawLine(QPointF(-30, 28), QPointF(30, 28));
        break;
    default:
        for (int i = 0; i < 3; ++i) p.drawArc(QRectF(-29 + i * 8, -29 + i * 8, 58 - i * 16, 58 - i * 16), 20 * 16, 280 * 16);
        break;
    }
    return art;
}

QPixmap stationArt(QSize size)
{
    QPixmap art(size);
    art.fill(Qt::transparent);
    QPainter painter(&art);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size.width() / 560., size.height() / 450.);
    QLinearGradient backdrop(0, 0, 560, 450);
    backdrop.setColorAt(0, QColor("#17273c"));
    backdrop.setColorAt(1, QColor("#0a131e"));
    painter.fillRect(QRectF(0, 0, 560, 450), backdrop);
    QRadialGradient halo(QPointF(330, 187), 280);
    halo.setColorAt(0, QColor(71, 220, 207, 89));
    halo.setColorAt(1, QColor(71, 220, 207, 0));
    painter.fillRect(QRectF(0, 0, 560, 450), halo);
    painter.setPen(QPen(QColor("#213b4d"), 1));
    for (int x = 25; x < 560; x += 35) painter.drawLine(x, 0, x, 450);
    for (int y = 20; y < 450; y += 35) painter.drawLine(0, y, 560, y);
    painter.setPen(QPen(QColor("#346071"), 1.2));
    painter.setBrush(Qt::NoBrush);
    for (int radius : {107, 136, 166}) painter.drawEllipse(QPointF(315, 191), radius, radius);
    painter.setPen(QPen(QColor("#66e2d5"), 2));
    painter.drawArc(QRectF(149, 25, 332, 332), 18 * 16, 80 * 16);
    painter.drawArc(QRectF(149, 25, 332, 332), 202 * 16, 88 * 16);
    const std::array<QColor, 3> tiers{QColor("#3a8b92"), QColor("#204b60"), QColor("#132936")};
    for (int i = 0; i < 3; ++i) {
        const qreal y = 155 + i * 37;
        const qreal pad = i * 32;
        painter.setBrush(tiers[i]);
        painter.setPen(QPen(QColor("#579da7"), 1.5));
        painter.drawPolygon(QPolygonF{{315, y - 58}, {414 + pad, y}, {315, y + 58 + i * 10}, {216 - pad, y}});
        painter.setPen(QPen(QColor("#83eee0"), 1.7));
        painter.drawLine(QPointF(315, y + 58 + i * 10), QPointF(414 + pad, y));
    }
    painter.setPen(QPen(QColor("#a8fff0"), 2));
    painter.setBrush(QColor("#76dfd4"));
    painter.drawPolygon(QPolygonF{{315, 72}, {333, 110}, {315, 147}, {297, 110}});
    painter.drawLine(315, 145, 315, 276);
    painter.setPen(QPen(QColor("#527c89"), 1));
    for (int i = 0; i < 7; ++i) {
        painter.drawLine(QPointF(85 + i * 15, 384), QPointF(125 + i * 15, 356));
        painter.drawLine(QPointF(395 + i * 15, 402), QPointF(435 + i * 15, 374));
    }
    return art;
}

Arena::Arena(Match &match, std::function<void()> changed, std::function<void()> close, QWidget *parent)
    : QWidget(parent), match_(match), changed_(std::move(changed))
{
    setFocusPolicy(Qt::StrongFocus);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(26, 18, 26, 16);
    root->setSpacing(10);
    auto *toolbar = new QHBoxLayout;
    banner_ = new QLabel;
    banner_->setObjectName("sectionTitle");
    auto *leave = new QPushButton("Exit match");
    connect(leave, &QPushButton::clicked, this, std::move(close));
    toolbar->addWidget(banner_, 1);
    toolbar->addWidget(leave);
    root->addLayout(toolbar);

    for (int player = 0; player < 2; ++player) {
        auto *line = new QHBoxLayout;
        auto *portrait = new QLabel;
        portrait->setPixmap(cardArt(player + 2, match_.side(player).fighter.faction, QSize(46, 46)));
        stats_[player] = new QLabel;
        stats_[player]->setObjectName("playerStats");
        health_[player] = new QProgressBar;
        health_[player]->setMaximum(match_.side(player).fighter.maxHealth);
        health_[player]->setFixedWidth(200);
        line->addWidget(portrait);
        line->addWidget(stats_[player], 1);
        line->addWidget(health_[player]);
        root->addLayout(line);

        if (player == 0) {
            hands_[0] = new QHBoxLayout;
            root->addLayout(hands_[0]);
        }
        auto *lane = new QGridLayout;
        lane->setHorizontalSpacing(3);
        for (int i = 0; i < laneSize; ++i) {
            auto *cell = new LaneCell([this, player, i](int index) {
                if (match_.turn() != player || match_.phase() != Phase::Placement) return;
                selected_ = index;
                placeAt(player, i);
            });
            cell->setObjectName("laneCell");
            cell->setMinimumSize(33, 54);
            cell->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            cell->setAccessibleName(QString("Player %1, block %2").arg(player + 1).arg(i + 1));
            connect(cell, &QPushButton::clicked, this, [this, player, i] { placeAt(player, i); });
            cells_[player][i] = cell;
            lane->addWidget(cell, 0, i);
        }
        root->addLayout(lane);
        if (player == 1) {
            hands_[1] = new QHBoxLayout;
            root->addLayout(hands_[1]);
        }
    }

    auto *actions = new QHBoxLayout;
    detail_ = new QLabel;
    detail_->setTextFormat(Qt::PlainText);
    detail_->setWordWrap(true);
    detail_->setMinimumHeight(36);
    spell_ = new QPushButton("Cast selected spell");
    pass_ = new QPushButton("Pass");
    meter_ = new QProgressBar;
    meter_->setRange(0, 100);
    meter_->setFormat("Strike timing · %p%");
    hit_ = new QPushButton("Strike  [Space]");
    hit_->setObjectName("primary");
    actions->addWidget(detail_, 1);
    actions->addWidget(meter_, 1);
    actions->addWidget(spell_);
    actions->addWidget(pass_);
    actions->addWidget(hit_);
    root->addLayout(actions);
    status_ = new QLabel;
    status_->setTextFormat(Qt::PlainText);
    status_->setWordWrap(true);
    status_->setObjectName("status");
    root->addWidget(status_);
    root->addStretch();
    connect(spell_, &QPushButton::clicked, this, [this] { playSpell(); });
    connect(pass_, &QPushButton::clicked, this, [this] { if (match_.pass()) changed_(); });
    connect(hit_, &QPushButton::clicked, this, [this] { if (strike) strike(meter_->value()); });
    strikeKey_ = new QShortcut(QKeySequence(Qt::Key_Space), this);
    strikeKey_->setContext(Qt::WidgetWithChildrenShortcut);
    connect(strikeKey_, &QShortcut::activated, hit_, &QPushButton::click);
    render();
}

void Arena::choose(int index)
{
    selected_ = index;
    refreshSelection();
    const auto &self = match_.side(match_.turn());
    detail_->setText(self.hidden ? "Concealed card selected. Choose a block, or cast it if it is a spell."
                                 : cardText(self.hand.at(index)));
}

void Arena::showCard(int player, int column)
{
    const auto &cell = match_.side(player).lane[column];
    if (cell.tile >= 0) {
        const auto &tile = match_.tile(cell.tile);
        detail_->setText(cardText(tile.card, match_.boss() && player == 1) +
                         (cell.broken ? "\nThis block has been broken." : QString()));
    } else {
        detail_->setText(column == match_.side(player).gap ? "Damaged block. Repair or move the gap before placing a card."
                                                           : QString("Empty block %1").arg(column + 1));
    }
}

void Arena::placeAt(int player, int column)
{
    const auto &cell = match_.side(player).lane[column];
    if (selected_ < 0 || cell.tile >= 0 || player != match_.turn() || match_.phase() != Phase::Placement) {
        showCard(player, column);
        return;
    }
    if (match_.play({selected_, column, -1})) {
        selected_ = -1;
        changed_();
    } else {
        status_->setText(match_.message());
    }
}

void Arena::playSpell()
{
    if (selected_ < 0) return;
    const auto &self = match_.side(match_.turn());
    if (occupiesLane(self.hand.at(selected_).effect)) {
        status_->setText("This card occupies a lane. Select an empty block.");
        return;
    }
    if (match_.play({selected_, -1, -1})) {
        selected_ = -1;
        changed_();
    } else {
        status_->setText(match_.message());
    }
}

void Arena::refreshSelection()
{
    for (int i = 0; i < int(handButtons_.size()); ++i) handButtons_[i]->setChecked(i == selected_);
    const auto &self = match_.side(match_.turn());
    spell_->setEnabled(selected_ >= 0 && (self.hidden || !occupiesLane(self.hand.at(selected_).effect)));
}

void Arena::render(bool handsChanged)
{
    const auto phase = match_.phase();
    const auto &current = match_.side(match_.turn());
    const bool handsActive = phase == Phase::Placement && !current.fighter.computer;
    banner_->setText(QString("Round %1 / %2     ·     %3").arg(match_.round()).arg(match_.lastRound()).arg(
        phase == Phase::Timeline ? "Timeline" : phase == Phase::Strike ? "Strike window" : phase == Phase::Finished ?
        "Match complete" : current.fighter.name + " to play"));
    const bool striking = phase == Phase::Strike;
    meter_->setVisible(striking);
    hit_->setVisible(striking);
    hit_->setEnabled(striking && !match_.side(match_.strikePlayer()).fighter.computer);
    strikeKey_->setEnabled(hit_->isEnabled() && striking);
    spell_->setVisible(handsActive);
    pass_->setVisible(handsActive);
    pass_->setEnabled(handsActive && match_.legalMoves().empty());
    status_->setText(striking ? QString("%1 can strike. Hit between 75% and 90% for 12 damage.")
                                 .arg(match_.side(match_.strikePlayer()).fighter.name) : match_.message());
    if (handsChanged) {
        selected_ = -1;
        handButtons_.clear();
        detail_->setText(handsActive ? "Select or drag a card onto your lane. Click a placed card to inspect it." : "");
    }

    for (int player = 0; player < 2; ++player) {
        const auto &side = match_.side(player);
        const auto &name = side.fighter.name;
        stats_[player]->setText(QString("%1   ·   %2     |     Damage %3     |     Plays left %4")
                               .arg(name, factions.at(side.fighter.faction))
                               .arg(match_.projectedDamage(player)).arg(turnsPerRound - side.plays));
        stats_[player]->setTextFormat(Qt::PlainText);
        health_[player]->setValue(side.hp);
        health_[player]->setFormat(QString("%1 / %2 HP").arg(side.hp).arg(side.fighter.maxHealth));
        for (int column = 0; column < laneSize; ++column) {
            auto *button = cells_[player][column];
            const auto &cell = side.lane[column];
            QString state = "empty";
            QString text = QString::number(column + 1);
            QString tooltip = text;
            if (column == side.gap) {
                state = "gap";
                text = "×\n" + text;
                tooltip = "Damaged block";
            } else if (cell.tile >= 0) {
                const auto &tile = match_.tile(cell.tile);
                state = cell.broken ? "broken" : player == 0 ? "allied" : "opposing";
                const bool secret = match_.boss() && player == 1;
                const QString value = tile.card.effect == Effect::Shield ? "S" : cell.broken ? "0" :
                    secret ? "?" : QString::number(cell.damage);
                text = QString("%1\n%2").arg(tile.card.power).arg(value);
                tooltip = cardText(tile.card, secret);
            }
            button->setText(text);
            button->setToolTip(tooltip.toHtmlEscaped());
            const bool cursor = match_.cursor() == column && phase != Phase::Placement;
            if (button->property("cellState").toString() != state || button->property("cursor").toBool() != cursor) {
                button->setProperty("cellState", state);
                button->setProperty("cursor", cursor);
                button->style()->unpolish(button);
                button->style()->polish(button);
            }
        }
        if (!handsChanged) continue;
        auto *hand = hands_[player];
        clearCards(hand);
        if (match_.boss() && player == 1) {
            auto *hint = new QLabel("The Overseer starts each round with a fortified lane.");
            hand->addWidget(hint);
            hint->show();
            continue;
        }
        const bool active = handsActive && match_.turn() == player;
        for (int i = 0; i < int(side.hand.size()); ++i) {
            const auto &card = side.hand.at(i);
            auto *button = new HandButton(i, active);
            button->setObjectName("handCard");
            button->setCheckable(active);
            button->setMinimumHeight(64);
            const bool hidden = side.hidden || side.fighter.computer;
            const auto span = occupiesLane(card.effect)
                ? (card.length == 1 ? QString("1 block") : QString("%1 blocks").arg(card.length))
                : QString("Instant");
            button->setText(hidden ? QString("Card %1").arg(i + 1) :
                                     QString("%1\n%2 · %3").arg(card.name, effectName(card.effect), span));
            if (!hidden) {
                button->setIcon(QIcon(cardArt(card.art, card.faction, QSize(40, 40))));
                button->setIconSize(QSize(40, 40));
                button->setToolTip(cardText(card).toHtmlEscaped());
            }
            if (active) {
                connect(button, &QPushButton::clicked, this, [this, i] { choose(i); });
                handButtons_.push_back(button);
            } else {
                connect(button, &QPushButton::clicked, this, [this, card, hidden] {
                    detail_->setText(hidden ? "This hand is concealed." : cardText(card));
                });
            }
            hand->addWidget(button, 1);
            button->show();
        }
    }
    refreshSelection();
}

void Arena::meter(int value) { meter_->setValue(value); }

void Arena::keyPressEvent(QKeyEvent *event)
{
    const int index = event->key() - Qt::Key_1;
    if (index >= 0 && index < int(handButtons_.size())) choose(index);
    else QWidget::keyPressEvent(event);
}
}
