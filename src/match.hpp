#pragma once

#include "cards.hpp"
#include <optional>
#include <random>

namespace relay {
inline constexpr int laneSize = 21;
inline constexpr int turnsPerRound = 4;
inline constexpr int deckSize = 20;

enum class Phase { Placement, Timeline, Strike, Finished };

struct Fighter {
    QString name;
    int faction = 0;
    int maxHealth = 100;
    std::vector<Card> deck;
    bool computer = false;
};

struct Cell {
    int tile = -1;
    int damage = 0;
    bool broken = false;
};

struct Tile {
    Card card;
    int owner;
    int start;
};

struct Combatant {
    Fighter fighter;
    std::vector<Card> hand;
    std::array<Cell, laneSize> lane{};
    int hp = 100;
    int gap = -1;
    int plays = 0;
    int handLimit = 5;
    bool hidden = false;
    bool hideNext = false;
    int dealt = 0;
    int bonusXp = 0;
    int bonusCoins = 0;
    std::vector<int> played;
};

struct Move {
    int hand = -1;
    int start = -1;
    int target = -1;
};

class Match {
public:
    Match(Fighter first, Fighter second, bool boss = false, bool strike = true,
          unsigned seed = std::random_device{}());

    const Combatant &side(int player) const { return sides_.at(player); }
    const Tile &tile(int index) const { return tiles_.at(index); }
    Phase phase() const { return phase_; }
    int turn() const { return turn_; }
    int round() const { return round_; }
    int lastRound() const { return lastRound_; }
    int cursor() const { return cursor_; }
    int winner() const { return winner_; }
    bool boss() const { return boss_; }
    int strikePlayer() const { return strikePlayer_; }
    const QString &message() const { return message_; }
    const std::optional<Card> &lastPlay() const { return lastPlay_; }

    int projectedDamage(int player) const;
    QString rejection(Move move) const;
    std::vector<Move> legalMoves() const;
    bool play(Move move);
    bool pass();
    void computerMove();
    void stepTimeline();
    void resolveStrike(int meter);
    int strikeValue(int tick) const;

private:
    std::array<Combatant, 2> sides_;
    std::vector<Tile> tiles_;
    std::mt19937 random_;
    Phase phase_ = Phase::Placement;
    int first_ = 0;
    int turn_ = 0;
    int round_ = 1;
    int lastRound_ = 4;
    int cursor_ = -1;
    int winner_ = -1;
    int strikePlayer_ = 0;
    int strikeOffset_ = 0;
    bool boss_;
    bool enableStrike_;
    QString message_;
    std::optional<Card> lastPlay_;

    int random(int upper);
    void resetRound();
    void refill(Combatant &side);
    void place(int player, Card card, int start);
    void clash(int column);
    void bonusFor(int player, int opposingTile);
    void applySpell(const Card &card, const Move &move, const Card &copied);
    void changePlaced(int id, int power, int damage);
    std::vector<int> activeTiles(int player) const;
    void finishTurn();
    void finishMatch();
    void finishRound();
    double score(Move move) const;
};
}
