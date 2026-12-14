#include "arena.hpp"

#include <QApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QShortcut>
#include <QStyle>

namespace relay {
namespace {
const auto cardMime = "application/x-circuit-relay-card";

void fontSize(QPainter &p, int size, bool bold = true)
{
    QFont font = p.font();
    font.setPixelSize(size);
    font.setBold(bold);
    p.setFont(font);
}

void drawCaption(QPainter &p, const QRect &box, const QString &text, const QColor &color)
{
    p.setPen(color);
    p.drawText(box, Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(text, Qt::ElideRight, box.width()));
}

class PlayerPanel : public QWidget {
public:
    PlayerPanel(const Match &game, int index) : game_(game), index_(index)
    {
        setMinimumWidth(166);
        setMaximumWidth(260);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto &side = game_.side(index_);
        const bool active = game_.phase() == Phase::Placement && game_.turn() == index_;
        const bool boss = game_.boss() && index_ == 1;
        const QColor accent = index_ ? "#ff65a6" : "#51eee5";
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath frame;
        frame.addRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 10, 10);
        p.setClipPath(frame);
        p.fillRect(rect(), QColor("#101326"));
        cover(p, QRectF(0, 0, width(), height() * .82), heroArt(side.fighter.faction, boss));
        QLinearGradient shade(0, 0, 0, height());
        shade.setColorAt(.1, QColor(7, 9, 21, 28));
        shade.setColorAt(.48, QColor(7, 9, 21, 160));
        shade.setColorAt(.82, QColor(7, 9, 21));
        p.fillRect(rect(), shade);

        const int base = height() - 13;
        const int w = width() - 24;
        fontSize(p, 11);
        p.fillRect(QRect(0, 0, 40, 23), accent);
        drawCaption(p, {10, 0, 29, 23}, index_ ? "P2" : "P1", QColor("#0a0c1a"));
        drawCaption(p, {12, base - 86, w, 16}, boss ? "BOSS" : factions[side.fighter.faction].toUpper(), accent);
        fontSize(p, 17);
        drawCaption(p, {12, base - 69, w, 22}, side.fighter.name, Qt::white);
        fontSize(p, 11);
        drawCaption(p, {12, base - 45, w, 15}, QString("%1 / %2 HP").arg(side.hp).arg(side.fighter.maxHealth), Qt::white);
        p.fillRect(12, base - 26, w, 5, QColor("#343655"));
        p.fillRect(12, base - 26, w * side.hp / side.fighter.maxHealth, 5, accent);
        const auto stats = QString("%1 DMG    /    %2 PLAYS").arg(game_.projectedDamage(index_)).arg(turnsPerRound - side.plays);
        drawCaption(p, {12, base - 15, w, 17}, stats, QColor("#d3dcf2"));
        p.setClipping(false);
        p.setPen(QPen(active ? accent : QColor("#454366"), active ? 2 : 1));
        p.drawPath(frame);
    }
private:
    const Match &game_;
    int index_;
};

class HandButton : public QPushButton {
public:
    HandButton(const Card &card, int index, bool active, bool hidden, int faction)
        : card_(card), index_(index), hidden_(hidden), affinity_(card.faction == faction)
    {
        setObjectName("handCard");
        setCheckable(active);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        setMinimumSize(76, 130);
        setCursor(active ? Qt::PointingHandCursor : Qt::ArrowCursor);
        setText(hidden ? QString("Card %1").arg(index + 1) : card.name + "\n" + effectName(card.effect));
        setAccessibleName(hidden ? text() : card.name + " " + handDescription(card, faction));
    }

    std::function<void(bool)> hover;

protected:
    void enterEvent(QEnterEvent *e) override
    {
        QPushButton::enterEvent(e);
        if (hover) hover(true);
        update();
    }
    void leaveEvent(QEvent *e) override
    {
        QPushButton::leaveEvent(e);
        if (hover) hover(false);
        update();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const QColor accent = hidden_ ? QColor("#886fe6") : factionColor(card_.faction);
        const int w = width(), h = height();
        QPainterPath frame;
        frame.addRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), 10, 10);
        p.setClipPath(frame);
        p.fillRect(rect(), QColor("#0f1023"));
        if (hidden_) {
            p.setPen(QPen(QColor("#302c58"), 1));
            for (int i = -h; i < w; i += 13) p.drawLine(i, h, i + h, 0);
            p.drawPixmap((w - 50) / 2, (h - 50) / 2, relayMark(50));
        } else {
            cover(p, QRectF(0, 0, w, h - 26), cardArt(card_));
            QLinearGradient fade(0, h * 0.27, 0, h - 7);
            fade.setColorAt(0, QColor(4, 5, 17, 0));
            fade.setColorAt(.53, QColor(5, 8, 24, 155));
            fade.setColorAt(.82, QColor(6, 8, 22, 249));
            fade.setColorAt(1, QColor("#090a1b"));
            p.fillRect(rect(), fade);
            const bool attack = card_.effect == Effect::Strike;
            const auto corner = attack ? QString::number(card_.power) : card_.effect == Effect::Heal ? "+" :
                                card_.effect == Effect::Shield ? "S" : "FX";
            fontSize(p, 12);
            p.setPen(Qt::NoPen);
            p.setBrush(accent);
            p.drawPolygon(QPolygonF{{0, 0}, {39, 0}, {32, 24}, {0, 24}});
            p.setPen(QColor("#090d19"));
            p.drawText(QRect(0, 0, 33, 24), Qt::AlignCenter, corner);
            if (isCheckable()) {
                p.fillRect(w - 26, 6, 20, 20, QColor(4, 7, 18, 194));
                p.setPen(Qt::white);
                p.drawText(QRect(w - 26, 6, 20, 20), Qt::AlignCenter, QString::number(index_ + 1));
            }
            fontSize(p, w > 155 ? 17 : 13);
            drawCaption(p, {10, h - 53, w - 19, 22}, card_.name, Qt::white);
            fontSize(p, w >= 145 ? 11 : 10);
            const QString tiles = QString("%1 BLK").arg(card_.length);
            QString stats = effectName(card_.effect).toUpper();
            if (attack) stats = QString("%1 DMG  /  %2").arg(card_.damage + (affinity_ ? 4 : 0)).arg(tiles);
            else if (card_.effect == Effect::Heal) stats = QString("+%1 HP  /  %2").arg(card_.damage).arg(tiles);
            else if (card_.effect == Effect::Shield) stats = "SHIELD  /  " + tiles;
            drawCaption(p, {10, h - 30, w - 19, 18}, stats, accent);
        }
        p.setClipping(false);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(isChecked() ? QColor("#ffffff") : underMouse() ? accent.lighter(140) : accent.darker(146),
                      isChecked() ? 3 : underMouse() ? 2.5 : 1.2));
        p.drawPath(frame);
        if (isChecked() || underMouse()) p.fillRect(15, h - 4, w - 30, 3, accent);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        origin_ = e->position().toPoint();
        QPushButton::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!isCheckable() || !(e->buttons() & Qt::LeftButton) ||
            (e->position().toPoint() - origin_).manhattanLength() < QApplication::startDragDistance()) return;
        auto *payload = new QMimeData;
        payload->setData(cardMime, QByteArray::number(index_));
        QDrag drag(this);
        drag.setMimeData(payload);
        drag.setPixmap(grab().scaled(110, 125, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        setDown(false);
        drag.exec(Qt::CopyAction);
    }

private:
    Card card_;
    int index_;
    bool hidden_, affinity_;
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
}

Arena::Arena(Match &match, std::function<void()> changed, std::function<void()> close, QWidget *parent)
    : CityBackdrop(Battle), match_(match), changed_(std::move(changed))
{
    if (parent) setParent(parent);
    setFocusPolicy(Qt::StrongFocus);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 12, 22, 12);
    root->setSpacing(9);
    auto *toolbar = new QHBoxLayout;
    auto *mark = new QLabel;
    mark->setPixmap(relayMark(38));
    toolbar->addWidget(mark);
    round_ = new QLabel;
    round_->setObjectName("brand");
    toolbar->addWidget(round_);
    banner_ = new QLabel;
    banner_->setTextFormat(Qt::PlainText);
    banner_->setObjectName("turn");
    banner_->setAlignment(Qt::AlignCenter);
    banner_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *leave = new QPushButton("Exit match");
    connect(leave, &QPushButton::clicked, this, std::move(close));
    toolbar->addWidget(banner_, 1);
    toolbar->addWidget(leave);
    root->addLayout(toolbar);

    for (int player = 0; player < 2; ++player) {
        auto *line = new QHBoxLayout;
        line->setSpacing(14);
        players_[player] = new PlayerPanel(match_, player);
        hands_[player] = new QHBoxLayout;
        hands_[player]->setSpacing(9);
        line->addWidget(players_[player], 2);
        line->addLayout(hands_[player], 10);
        if (player == 0) root->addLayout(line, 1);
        auto *lane = new QHBoxLayout;
        lane->setSpacing(4);
        for (int i = 0; i < laneSize; ++i) {
            auto *cell = new LaneCell([this, player, i](int index) {
                if (match_.turn() != player || match_.phase() != Phase::Placement ||
                    index < 0 || index >= int(handButtons_.size())) return;
                choose(index);
                placeAt(player, i);
            });
            cell->setObjectName("laneCell");
            cell->setMinimumSize(30, 52);
            cell->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            cell->setAccessibleName(QString("Player %1, block %2").arg(player + 1).arg(i + 1));
            connect(cell, &QPushButton::clicked, this, [this, player, i] { placeAt(player, i); });
            cells_[player][i] = cell;
            lane->addWidget(cell, 1);
        }
        root->addLayout(lane);
        if (player == 1) root->addLayout(line, 1);
    }

    auto *dock = new QFrame;
    dock->setObjectName("abilityDock");
    dock->setFixedHeight(100);
    auto *actions = new QHBoxLayout(dock);
    actions->setContentsMargins(13, 8, 13, 8);
    actions->setSpacing(13);
    detailIcon_ = new QLabel;
    detailIcon_->setFixedSize(72, 72);
    detailIcon_->setAlignment(Qt::AlignCenter);
    actions->addWidget(detailIcon_);
    auto *description = new QVBoxLayout;
    description->setSpacing(1);
    detailTitle_ = new QLabel;
    detailTitle_->setObjectName("abilityName");
    detail_ = new QLabel;
    detail_->setObjectName("abilityText");
    detail_->setWordWrap(true);
    for (auto *line : {detailTitle_, detail_}) {
        line->setTextFormat(Qt::PlainText);
        line->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        description->addWidget(line);
    }
    actions->addLayout(description, 1);
    spell_ = new QPushButton("Cast selected spell");
    pass_ = new QPushButton("Pass");
    meter_ = new QProgressBar;
    meter_->setRange(0, 100);
    meter_->setFormat("Strike timing · %p%");
    hit_ = new QPushButton("Strike  [Space]");
    hit_->setObjectName("primary");
    actions->addWidget(meter_, 1);
    actions->addWidget(spell_);
    actions->addWidget(pass_);
    actions->addWidget(hit_);
    root->addWidget(dock);
    status_ = new QLabel;
    status_->setTextFormat(Qt::PlainText);
    status_->setObjectName("status");
    status_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    root->addWidget(status_);
    connect(spell_, &QPushButton::clicked, this, [this] { playSpell(); });
    connect(pass_, &QPushButton::clicked, this, [this] { if (match_.pass()) changed_(); });
    connect(hit_, &QPushButton::clicked, this, [this] { if (strike) strike(meter_->value()); });
    strikeKey_ = new QShortcut(QKeySequence(Qt::Key_Space), this);
    strikeKey_->setContext(Qt::WidgetWithChildrenShortcut);
    connect(strikeKey_, &QShortcut::activated, hit_, &QPushButton::click);
    render();
}

void Arena::preview(const Card &card, int character)
{
    detailIcon_->setPixmap(portrait(cardArt(card), QSize(70, 70), factionColor(card.faction)));
    detailTitle_->setText(QString("%1   /   %2   /   %3").arg(card.name, factions.at(card.faction), effectName(card.effect)));
    detail_->setText(handDescription(card, character));
}

void Arena::restorePreview()
{
    const auto &self = match_.side(match_.turn());
    if (selected_ >= 0 && !self.hidden && selected_ < int(self.hand.size())) {
        preview(self.hand.at(selected_), self.fighter.faction);
        return;
    }
    detailIcon_->setPixmap(relayMark(48));
    if (match_.phase() == Phase::Strike) {
        detailTitle_->setText("Strike window");
        detail_->setText("Hit 75–90% for 12 damage. Other readings of 55% or more deal 5.");
    } else if (match_.phase() == Phase::Timeline) {
        detailTitle_->setText("Resolving lanes");
        detail_->setText("Each column resolves simultaneously. A lethal hit ends the match.");
    } else {
        detailTitle_->setText(self.hidden ? "Concealed hand" : "Card abilities");
        detail_->setText("Hover over a hand card to inspect it. Click or drag to play. Select a placed block to inspect its stats.");
    }
}

void Arena::choose(int index)
{
    selected_ = index;
    refreshSelection();
    restorePreview();
}

void Arena::showCard(int player, int column)
{
    const auto &cell = match_.side(player).lane[column];
    if (cell.tile >= 0) {
        const auto &card = match_.tile(cell.tile).card;
        detailTitle_->setText(QString("Lane %1   /   Block %2").arg(player + 1).arg(column + 1));
        detailIcon_->setPixmap(portrait(cardArt(card), QSize(70, 70), factionColor(card.faction)));
        detail_->setText(cardText(card, match_.boss() && player == 1) +
                         (cell.broken ? "   /   Broken block" : QString()));
    } else {
        detailIcon_->setPixmap(relayMark(46));
        detailTitle_->setText(QString("Block %1").arg(column + 1));
        detail_->setText(column == match_.side(player).gap ? "Damaged block. Repair or move the gap before placing a card."
                                                           : "Empty block");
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

void Arena::drawHand(int player, bool active)
{
    auto *hand = hands_[player];
    while (auto *item = hand->takeAt(0)) {
        auto *widget = item->widget();
        if (auto *old = dynamic_cast<HandButton *>(widget)) old->hover = {};
        widget->hide();
        widget->deleteLater();
        delete item;
    }
    const auto &side = match_.side(player);
    if (match_.boss() && player == 1) {
        auto *hint = new QLabel("The Overseer reinforces two surviving cards each round.\nIndividual block damage is hidden.");
        hint->setObjectName("turn");
        hint->setAlignment(Qt::AlignCenter);
        hint->setWordWrap(true);
        hand->addWidget(hint);
        hint->show();
        return;
    }
    const bool hidden = side.hidden || side.fighter.computer;
    for (int i = 0; i < int(side.hand.size()); ++i) {
        const auto &card = side.hand[i];
        auto *button = new HandButton(card, i, active, hidden, side.fighter.faction);
        if (!hidden) {
            button->hover = [this, card, character = side.fighter.faction](bool entered) {
                if (entered) preview(card, character);
                else restorePreview();
            };
        }
        if (active) {
            connect(button, &QPushButton::clicked, this, [this, i] { choose(i); });
            handButtons_.push_back(button);
        } else if (!hidden) {
            connect(button, &QPushButton::clicked, this, [this, card, character = side.fighter.faction] {
                preview(card, character);
            });
        }
        hand->addWidget(button, 1);
        button->show();
    }
}

void Arena::render(bool handsChanged)
{
    const auto phase = match_.phase();
    const auto &current = match_.side(match_.turn());
    const bool handsActive = phase == Phase::Placement && !current.fighter.computer;
    round_->setText(QString("ROUND   %1 / %2").arg(match_.round()).arg(match_.lastRound()));
    banner_->setText(phase == Phase::Timeline ? "Timeline" : phase == Phase::Strike ? "Strike window" :
                    phase == Phase::Finished ? "Match complete" : current.fighter.name + " to play");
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
        restorePreview();
    }
    for (int player = 0; player < 2; ++player) {
        const auto &side = match_.side(player);
        players_[player]->update();
        for (int column = 0; column < laneSize; ++column) {
            auto *button = cells_[player][column];
            const auto &cell = side.lane[column];
            QString state = "empty";
            QString text = QString::number(column + 1);
            if (column == side.gap) {
                state = "gap";
                text = "×\n" + text;
            } else if (cell.tile >= 0) {
                const auto &tile = match_.tile(cell.tile);
                state = cell.broken ? "broken" : player == 0 ? "allied" : "opposing";
                const bool secret = match_.boss() && player == 1;
                const QString value = cell.broken ? "0" : tile.card.effect == Effect::Shield ? "S" :
                    secret ? "?" : QString::number(cell.damage);
                text = QString("%1\n%2").arg(cell.broken ? 0 : tile.card.power).arg(value);
            }
            button->setText(text);
            const bool cursor = match_.cursor() == column && phase != Phase::Placement;
            if (button->property("cellState").toString() != state || button->property("timeline").toBool() != cursor) {
                button->setProperty("cellState", state);
                button->setProperty("timeline", cursor);
                button->style()->unpolish(button);
                button->style()->polish(button);
                button->update();
            }
        }
        if (handsChanged) drawHand(player, handsActive && match_.turn() == player);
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
