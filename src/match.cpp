#include "match.hpp"

#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace relay {
namespace {
bool live(const Cell &cell) { return cell.tile >= 0 && !cell.broken; }
int partDamage(int damage, int length, int offset)
{
    return damage / length + (offset < damage % length ? 1 : 0);
}
}

Match::Match(Fighter first, Fighter second, bool boss, bool strike, unsigned seed)
    : random_(seed), boss_(boss), enableStrike_(strike)
{
    sides_[0].fighter = std::move(first);
    sides_[1].fighter = std::move(second);
    for (auto &side : sides_) {
        if (side.fighter.deck.empty() || side.fighter.maxHealth < 1)
            throw std::invalid_argument("Each fighter needs a usable deck and positive health.");
        side.hp = side.fighter.maxHealth;
    }
    first_ = random(2);
    resetRound();
}

int Match::random(int upper)
{
    return std::uniform_int_distribution<int>(0, upper - 1)(random_);
}

void Match::resetRound()
{
    tiles_.clear();
    cursor_ = -1;
    phase_ = Phase::Placement;
    turn_ = first_;
    for (auto &side : sides_) {
        side.lane.fill({});
        side.gap = random(laneSize);
        side.hand.clear();
        side.plays = 0;
        side.handLimit = 5;
        side.hidden = side.hideNext;
        side.hideNext = false;
        refill(side);
        if (side.hidden) std::shuffle(side.hand.begin(), side.hand.end(), random_);
    }
    if (boss_) {
        sides_[1].gap = -1;
        sides_[1].hand.clear();
        const auto &deck = sides_[1].fighter.deck;
        for (int start : {1, 5, 9, 13, 17}) {
            Card card = deck.at((start + round_) % deck.size());
            card.effect = Effect::Strike;
            card.length = 3;
            card.damage = 10 + start / 4;
            card.power = 37 + start + round_ * 3;
            place(1, card, start);
        }
    }
    message_ = QString("Round %1 of %2 · %3 to play").arg(round_).arg(lastRound_).arg(side(turn_).fighter.name);
}

void Match::refill(Combatant &player)
{
    const auto &deck = player.fighter.deck;
    while (int(player.hand.size()) < player.handLimit) {
        const auto special = std::count_if(player.hand.begin(), player.hand.end(), [](const Card &c) {
            return c.effect != Effect::Strike;
        });
        std::vector<const Card *> pool;
        for (const auto &card : deck)
            if (special < player.handLimit / 2 || card.effect == Effect::Strike) pool.push_back(&card);
        if (pool.empty()) for (const auto &card : deck) pool.push_back(&card);
        player.hand.push_back(*pool.at(random(int(pool.size()))));
    }
}

QString Match::rejection(Move move) const
{
    const auto &self = side(turn_);
    const auto &other = side(1 - turn_);
    if (phase_ != Phase::Placement || (boss_ && turn_ == 1)) return "Placement is unavailable.";
    if (move.hand < 0 || move.hand >= int(self.hand.size())) return "Choose a card from the current hand.";
    const Card &card = self.hand.at(move.hand);
    if (occupiesLane(card.effect)) {
        if (move.start < 0 || move.start > laneSize - card.length) return "The card must fit inside the lane.";
        for (int i = move.start; i < move.start + card.length; ++i)
            if (i == self.gap || self.lane.at(i).tile >= 0) return "A gap or an existing card blocks that placement.";
    }
    if (card.effect == Effect::Copy &&
        (move.target < 0 || move.target == move.hand || move.target >= int(self.hand.size())))
        return "Choose a different card in your hand to copy.";
    if (card.effect == Effect::Boost && activeTiles(turn_).empty()) return "Place an allied card before boosting it.";
    if (card.effect == Effect::Weaken && other.hand.empty()) return "There are no opposing hand cards to weaken.";
    if (card.effect == Effect::Steal && (other.hand.empty() || other.handLimit <= 3 || self.handLimit >= 6))
        return "This hand cannot receive a stolen card.";
    if (card.effect == Effect::Shorten && lastRound_ == round_) return "This is already the last round.";
    if ((card.effect == Effect::Shift || card.effect == Effect::Repair) && self.gap < 0 && other.gap < 0)
        return "There are no gaps left.";
    if (card.effect == Effect::Conceal && lastRound_ == round_) return "There is no following round to conceal.";
    return {};
}

std::vector<Move> Match::legalMoves() const
{
    std::vector<Move> moves;
    const auto &hand = side(turn_).hand;
    for (int i = 0; i < int(hand.size()); ++i) {
        const Effect effect = hand[i].effect;
        const int options = occupiesLane(effect) ? laneSize : effect == Effect::Copy ? int(hand.size()) : 1;
        for (int j = 0; j < options; ++j) {
            Move move{i, j, j};
            if (rejection(move).isEmpty()) moves.push_back(move);
        }
    }
    return moves;
}

bool Match::play(Move move)
{
    lastPlay_.reset();
    const QString error = rejection(move);
    if (!error.isEmpty()) {
        message_ = error;
        return false;
    }
    auto &self = sides_[turn_];
    Card card = self.hand.at(move.hand);
    lastPlay_ = card;
    const Card copied = card.effect == Effect::Copy ? self.hand.at(move.target) : Card{};
    const QString cardName = self.hidden ? "a concealed card" : card.name;
    message_ = self.fighter.name + " played " + cardName;
    self.hand.erase(self.hand.begin() + move.hand);
    if (card.id > 0) self.played.push_back(card.id);
    if (occupiesLane(card.effect)) {
        if (card.effect == Effect::Strike && card.faction == self.fighter.faction) card.damage += 4;
        place(turn_, card, move.start);
    } else {
        applySpell(card, move, copied);
    }
    refill(self);
    if (self.hand.size() % 2 == 1) {
        auto &center = self.hand.at(self.hand.size() / 2);
        if (center.faction == card.faction && random(100) < 20 + 5 * card.faction) {
            center.power += 3;
            if (center.effect == Effect::Strike) center.damage += 2;
        }
    }
    finishTurn();
    return true;
}

bool Match::pass()
{
    lastPlay_.reset();
    if (phase_ != Phase::Placement || !legalMoves().empty()) return false;
    message_ = side(turn_).fighter.name + " has no legal placement or spell.";
    finishTurn();
    return true;
}

void Match::place(int player, Card card, int start)
{
    const int id = int(tiles_.size());
    tiles_.push_back({std::move(card), player, start});
    const auto &placed = tiles_.back().card;
    for (int j = 0; j < placed.length; ++j) {
        sides_[player].lane[start + j] = {id, partDamage(placed.damage, placed.length, j), false};
        clash(start + j);
    }
}

void Match::clash(int column)
{
    auto &left = sides_[0].lane[column];
    auto &right = sides_[1].lane[column];
    if (!live(left) || !live(right)) return;
    const Card &a = tile(left.tile).card;
    const Card &b = tile(right.tile).card;
    if (a.effect == Effect::Heal || b.effect == Effect::Heal) return;
    const int powerA = a.effect == Effect::Shield ? 10000 : a.power;
    const int powerB = b.effect == Effect::Shield ? 10000 : b.power;
    if (powerA <= powerB) left.broken = true;
    if (powerB <= powerA) right.broken = true;
    if (left.broken && !right.broken) bonusFor(1, left.tile);
    if (right.broken && !left.broken) bonusFor(0, right.tile);
}

void Match::bonusFor(int player, int opposingTile)
{
    const auto &target = tile(opposingTile);
    const auto &lane = side(target.owner).lane;
    for (int i = target.start; i < target.start + target.card.length; ++i)
        if (lane[i].tile != opposingTile || live(lane[i])) return;
    auto &winner = sides_[player];
    const int choice = random(100);
    if (choice < 40 && winner.handLimit == 5 && !(boss_ && player == 1)) {
        winner.handLimit = 6;
        refill(winner);
        message_ += " · extra draw";
    } else if (choice < 75) {
        winner.bonusXp += 5;
        message_ += " · +5 bonus XP";
    } else {
        winner.bonusCoins += 8;
        message_ += " · +8 bonus coins";
    }
}

std::vector<int> Match::activeTiles(int player) const
{
    std::vector<int> result;
    for (const auto &cell : side(player).lane)
        if (live(cell) && (result.empty() || result.back() != cell.tile)) result.push_back(cell.tile);
    return result;
}

void Match::changePlaced(int id, int power, int damage)
{
    auto &target = tiles_.at(id);
    target.card.power += power;
    target.card.damage += damage;
    for (int j = 0; j < target.card.length; ++j) {
        auto &cell = sides_[target.owner].lane[target.start + j];
        cell.damage = partDamage(target.card.damage, target.card.length, j);
    }
}

void Match::applySpell(const Card &card, const Move &, const Card &copied)
{
    auto &self = sides_[turn_];
    auto &other = sides_[1 - turn_];
    switch (card.effect) {
    case Effect::Boost: {
        const auto active = activeTiles(turn_);
        const int id = active.at(random(int(active.size())));
        changePlaced(id, 8, tile(id).card.effect == Effect::Strike ? 5 : 0);
        break;
    }
    case Effect::Shift:
        for (auto &side : sides_) {
            if (side.gap < 0) continue;
            std::vector<int> empty;
            for (int i = 0; i < laneSize; ++i)
                if (i != side.gap && side.lane[i].tile < 0) empty.push_back(i);
            if (!empty.empty()) side.gap = empty.at(random(int(empty.size())));
        }
        break;
    case Effect::Repair:
        self.gap = other.gap = -1;
        break;
    case Effect::Shorten:
        --lastRound_;
        break;
    case Effect::Steal: {
        const int i = random(int(other.hand.size()));
        self.hand.push_back(other.hand.at(i));
        other.hand.erase(other.hand.begin() + i);
        --other.handLimit;
        self.handLimit = 6;
        break;
    }
    case Effect::Weaken: {
        const int n = int(other.hand.size());
        const int first = random(n);
        const int second = n > 1 ? (first + 1 + random(n - 1)) % n : first;
        auto &damage = other.hand.at(first).damage;
        auto &power = other.hand.at(second).power;
        damage = std::max(0, damage - 7);
        power = std::max(0, power - 10);
        break;
    }
    case Effect::Copy:
        self.hand.push_back(copied);
        self.handLimit = 6;
        break;
    case Effect::Conceal:
        other.hideNext = true;
        break;
    default:
        break;
    }
}

int Match::projectedDamage(int player) const
{
    int total = 0;
    for (const auto &cell : side(player).lane)
        if (live(cell) && tile(cell.tile).card.effect == Effect::Strike) total += cell.damage;
    return total;
}

void Match::finishTurn()
{
    ++sides_[turn_].plays;
    const int next = 1 - turn_;
    if (side(next).plays < turnsPerRound) {
        turn_ = next;
    } else if (side(turn_).plays == turnsPerRound) {
        phase_ = Phase::Timeline;
    }
}

void Match::stepTimeline()
{
    if (phase_ != Phase::Timeline) return;
    ++cursor_;
    int delta[2]{};
    for (int player = 0; player < 2; ++player) {
        const auto &cell = side(player).lane[cursor_];
        if (!live(cell)) continue;
        const auto effect = tile(cell.tile).card.effect;
        if (effect == Effect::Heal) delta[player] += cell.damage;
        if (effect == Effect::Strike) {
            delta[1 - player] -= cell.damage;
            sides_[player].dealt += cell.damage;
        }
    }
    for (int p = 0; p < 2; ++p)
        sides_[p].hp = std::clamp(side(p).hp + delta[p], 0, side(p).fighter.maxHealth);
    message_ = QString("Timeline %1 / %2 · HP change %3 / %4").arg(cursor_ + 1).arg(laneSize)
                   .arg(delta[0]).arg(delta[1]);
    if (side(0).hp == 0 || side(1).hp == 0) {
        finishMatch();
    } else if (cursor_ == laneSize - 1) {
        if (enableStrike_) {
            phase_ = Phase::Strike;
            strikePlayer_ = random(2);
            strikeOffset_ = random(40);
        } else {
            finishRound();
        }
    }
}

int Match::strikeValue(int tick) const
{
    const int angle = (tick * 7 + strikeOffset_) % 200;
    return angle <= 100 ? angle : 200 - angle;
}

void Match::resolveStrike(int meter)
{
    if (phase_ != Phase::Strike) return;
    const int damage = meter >= 75 && meter <= 90 ? 12 : meter >= 55 && meter <= 100 ? 5 : 0;
    auto &target = sides_[1 - strikePlayer_];
    target.hp = std::max(0, target.hp - damage);
    sides_[strikePlayer_].dealt += damage;
    message_ = QString("%1 struck for %2 HP.").arg(side(strikePlayer_).fighter.name).arg(damage);
    if (target.hp == 0) finishMatch();
    else finishRound();
}

void Match::finishRound()
{
    if (round_ >= lastRound_) {
        finishMatch();
    } else {
        ++round_;
        first_ = 1 - first_;
        resetRound();
    }
}

void Match::finishMatch()
{
    phase_ = Phase::Finished;
    winner_ = side(0).hp == side(1).hp ? -1 : side(0).hp > side(1).hp ? 0 : 1;
    message_ = winner_ < 0 ? QString("Draw") : side(winner_).fighter.name + " wins";
}

double Match::score(Move move) const
{
    const auto &self = side(turn_);
    const auto &other = side(1 - turn_);
    const auto &card = self.hand.at(move.hand);
    switch (card.effect) {
    case Effect::Heal:
        return std::min(self.fighter.maxHealth - self.hp + projectedDamage(1 - turn_), card.damage) * 1.1;
    case Effect::Shorten:
        return self.hp + projectedDamage(turn_) > other.hp + projectedDamage(1 - turn_) + 20 ? 21 : -12;
    case Effect::Boost: return 12;
    case Effect::Repair: return self.gap < 0 ? 0 : 5;
    case Effect::Shift: return 4;
    case Effect::Weaken: return 10;
    case Effect::Steal: return 14;
    case Effect::Copy: return self.hand.at(move.target).damage * 0.4;
    case Effect::Conceal: return 10;
    default: break;
    }
    const int damage = card.damage + (card.faction == self.fighter.faction && card.effect == Effect::Strike ? 4 : 0);
    double value = 0;
    for (int j = 0; j < card.length; ++j) {
        const auto &cell = other.lane.at(move.start + j);
        const double early = 1.2 - (move.start + j) * 0.018;
        const Card *opponent = live(cell) ? &tile(cell.tile).card : nullptr;
        const bool blocks = opponent && opponent->effect == Effect::Strike &&
                            (card.effect == Effect::Shield || card.power >= opponent->power);
        if (blocks) value += early * (cell.damage + 2);
        const bool survives = !opponent || opponent->effect == Effect::Heal ||
                              (opponent->effect == Effect::Strike && card.power > opponent->power);
        if (survives && card.effect == Effect::Strike) value += early * partDamage(damage, card.length, j);
    }
    return value;
}

void Match::computerMove()
{
    lastPlay_.reset();
    if (phase_ != Phase::Placement || !side(turn_).fighter.computer) return;
    if (boss_ && turn_ == 1) {
        message_ = "The Overseer holds its line.";
        if (side(1).plays == 0) {
            auto active = activeTiles(1);
            std::shuffle(active.begin(), active.end(), random_);
            for (int i = 0; i < std::min(int(active.size()), 2); ++i) changePlaced(active[i], 1, 0);
            message_ = "The Overseer reinforces up to two surviving cards.";
        }
        finishTurn();
        return;
    }
    const auto moves = legalMoves();
    if (moves.empty()) { pass(); return; }
    if (side(turn_).hidden) {
        play(moves.at(random(int(moves.size()))));
        return;
    }
    auto best = std::max_element(moves.begin(), moves.end(), [this](Move a, Move b) { return score(a) < score(b); });
    play(*best);
}
}
