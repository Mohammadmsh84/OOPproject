#pragma once

#include <QString>
#include <array>
#include <vector>

namespace relay {
enum class Effect { Strike, Shield, Heal, Boost, Shift, Repair, Shorten, Steal, Weaken, Copy, Conceal };

struct Card {
    int id = 0;
    QString name;
    int faction = 0;
    Effect effect = Effect::Strike;
    int power = 10;
    int length = 1;
    int damage = 10;
    int price = 100;
    int unlock = 1;
    int upgrade = 50;
    int art = 0;
};

inline const std::array<QString, 4> factions{"Vanguard", "Current", "Foundry", "Signal"};
inline const std::array<QString, 5> stages{"Outer Ring", "Current Station", "Foundry Gate", "Signal Tower", "The Overseer"};
inline constexpr int maxCardLevel = 5;
std::vector<Card> initialCards();
QString effectName(Effect effect);
QString cardText(const Card &card, bool hideDamage = false);
bool occupiesLane(Effect effect);
bool isPhaseOneSpell(Effect effect);
Card withLevel(Card card, int level);
int upgradePrice(const Card &card, int level);
int requiredLevel(const Card &card, int level);
int xpTarget(int level);
int maxHp(int level);
}
