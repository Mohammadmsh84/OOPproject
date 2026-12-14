#include "cards.hpp"

#include <algorithm>
#include <cmath>

namespace relay {
std::vector<Card> initialCards()
{
    const std::array<QString, 24> names{
        "Scout Beacon", "Rampart", "Sun Lance", "Shieldline", "Rail Rider", "Daybreak",
        "Slipstream", "Breakwater", "Riptide", "Vortex", "Undertow", "Cloudburst",
        "Arc Hammer", "Iron Gate", "Kiln Burst", "Bellows", "Forge Crane", "Rebar",
        "Phase Ping", "Relay Spike", "Static Trap", "Night Signal", "Echo Array", "Longwave"
    };
    const int powers[]{22, 64, 42, 75, 35, 29, 34, 58, 46, 28, 73, 39,
                       58, 82, 35, 30, 66, 49, 25, 45, 54, 72, 32, 38};
    const int lengths[]{1, 2, 3, 2, 4, 5, 1, 2, 3, 4, 2, 5,
                        2, 1, 3, 4, 2, 3, 1, 2, 3, 2, 4, 5};
    const int damages[]{14, 14, 25, 12, 36, 44, 13, 17, 26, 34, 13, 42,
                        16, 10, 29, 36, 15, 23, 16, 22, 24, 12, 38, 48};
    std::vector<Card> result;
    for (int i = 0; i < int(names.size()); ++i)
        result.push_back({i + 1, names[i], i / 6, Effect::Strike, powers[i], lengths[i],
                          damages[i], 75 + i * 5, 1 + i % 3, 45 + i * 3, i % 6});
    const std::array<QString, 10> spells{"Hardlight", "Field Medic", "Overclock", "Fault Shift",
        "Patch Crew", "Clock Cut", "Intercept", "Signal Jam", "Mirror Cache", "Blackout"};
    for (int i = 0; i < int(spells.size()); ++i)
        result.push_back({101 + i, spells[i], i % 4, Effect(i + 1), i == 0 ? 101 : 0,
                          i == 0 ? 2 : 1, i == 1 ? 18 : 0, 130 + i * 8, 2, 70, i % 6});
    return result;
}

QString effectName(Effect effect)
{
    static const std::array<QString, 11> names{"Attack", "Shield", "Heal", "Boost", "Shift gaps",
        "Repair gaps", "Shorten match", "Steal hand card", "Weaken hand", "Copy hand card", "Conceal hand"};
    return names.at(int(effect));
}

QString cardText(const Card &c, bool hideDamage)
{
    const QString damage = hideDamage ? "?" : QString::number(c.damage);
    const QString header = QString("%1 · %2 · %3").arg(c.name, factions.at(c.faction), effectName(c.effect));
    if (c.effect == Effect::Strike)
        return header + QString("\nPower %1 · %2 blocks · Damage %3").arg(c.power).arg(c.length).arg(damage);
    if (c.effect == Effect::Shield)
        return header + QString("\nBreaks opposing attack blocks across %1 cells.").arg(c.length);
    if (c.effect == Effect::Heal)
        return header + QString("\nHeals %1 HP during the timeline and survives clashes.").arg(damage);
    static const std::array<QString, 8> descriptions{
        "Strengthens a random surviving allied card already on the board.",
        "Moves existing gaps to unoccupied cells on both lanes.",
        "Repairs both lanes' gaps.",
        "Removes one future round.",
        "Moves a random opposing hand card into your hand.",
        "Weakens damage on one opposing hand card and power on another.",
        "Copies another card from your hand.",
        "Shuffles and hides the opponent's hand in the next round."
    };
    return header + "\n" + descriptions.at(int(c.effect) - int(Effect::Boost));
}

bool occupiesLane(Effect effect)
{
    return effect == Effect::Strike || effect == Effect::Shield || effect == Effect::Heal;
}

bool isPhaseOneSpell(Effect effect)
{
    return effect == Effect::Steal || effect == Effect::Copy || effect == Effect::Conceal;
}

Card withLevel(Card card, int level)
{
    const int levels = std::clamp(level, 1, maxCardLevel) - 1;
    if (card.effect == Effect::Strike) card.power += 5 * levels;
    if (card.effect == Effect::Strike || card.effect == Effect::Heal) card.damage += 3 * levels;
    return card;
}

int upgradePrice(const Card &card, int level)
{
    return int(std::ceil(card.upgrade * std::pow(1.25, level - 1)));
}

int requiredLevel(const Card &card, int level) { return card.unlock + level - 1; }
int xpTarget(int level) { return 100 + 50 * (level - 1); }
int maxHp(int level) { return 100 + 10 * (level - 1); }
}
