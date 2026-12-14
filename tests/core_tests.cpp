#include "store.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <algorithm>
#include <iostream>

namespace {
using namespace relay;

void check(bool good, const char *description)
{
    if (!good) throw std::runtime_error(description);
}

template <class Function>
void rejects(Function call, const char *description)
{
    try { call(); } catch (const RuleError &) { return; }
    throw std::runtime_error(description);
}

Fighter fighter(const QString &name, Card card, int health = 100, bool ai = false)
{
    return {name, 0, health, {card}, ai};
}

int freeColumn(const Match &game, int length, int from = 0)
{
    const auto &self = game.side(game.turn());
    for (int i = from; i <= laneSize - length; ++i) {
        bool clear = true;
        for (int j = i; j < i + length; ++j) clear = clear && j != self.gap && self.lane[j].tile < 0;
        if (clear) return i;
    }
    throw std::runtime_error("No free column for test");
}

void finish(Match &game)
{
    int limit = 1000;
    while (game.phase() != Phase::Finished && --limit > 0) {
        switch (game.phase()) {
        case Phase::Placement:
            if (game.side(game.turn()).fighter.computer) game.computerMove();
            else {
                const auto moves = game.legalMoves();
                if (moves.empty()) check(game.pass(), "A stuck hand may pass");
                else check(game.play(moves.front()), "A legal move succeeds");
            }
            break;
        case Phase::Timeline: game.stepTimeline(); break;
        case Phase::Strike: game.resolveStrike(83); break;
        default: break;
        }
    }
    check(game.phase() == Phase::Finished, "Matches terminate");
}

void boardAndCombat()
{
    const Card attack{1, "Attack", 0, Effect::Strike, 40, 3, 10};
    const Card strong{2, "Strong", 1, Effect::Strike, 65, 3, 25};
    Match game(fighter("A", attack), fighter("B", strong), false, true, 42);
    const int first = game.turn();
    check(game.side(0).hand.size() == 5 && game.side(1).hand.size() == 5, "Starts with five cards");
    check(!game.play({0, -1, -1}) && game.turn() == first, "Invalid placement does not consume the turn");
    check(!game.lastPlay(), "Rejected placements produce no sound event");

    int col = 0;
    for (; col < 19; ++col)
        if ((game.side(0).gap < col || game.side(0).gap >= col + 3) &&
            (game.side(1).gap < col || game.side(1).gap >= col + 3)) break;
    check(game.play({0, col, -1}), "First placement fits");
    check(game.lastPlay() && game.lastPlay()->id == (first == 0 ? 1 : 2), "Sound event uses the played card before the refill");
    check(game.projectedDamage(first) == (first == 0 ? 14 : 25), "Faction bonus and damage split");
    check(game.play({0, col, -1}), "Opposing placement fits");
    check(game.projectedDamage(0) == 0 && game.projectedDamage(1) == 25, "All weaker opposing blocks break");
    check(game.side(0).lane[col].broken && game.side(0).lane[col + 2].broken, "Damage is lost per broken block");
    finish(game);
    check(game.winner() == 1, "The stronger lane wins this fixture");

    Match tied(fighter("A", attack), fighter("B", attack), false, false, 42);
    check(tied.play({0, col, -1}) && tied.play({0, col, -1}), "Opposing equal cards can be placed");
    check(tied.projectedDamage(0) == 0 && tied.projectedDamage(1) == 0, "Equal power breaks both blocks");

    const Card heal{102, "Heal", 0, Effect::Heal, 0, 3, 25};
    Match healing(fighter("A", heal), fighter("B", strong), false, false, 42);
    check(healing.play({0, col, -1}) && healing.play({0, col, -1}), "Heal and attack may overlap");
    check(!healing.side(0).lane[col].broken, "Healing blocks survive clashes");

    const Card shield{101, "Shield", 0, Effect::Shield, 101, 2, 0};
    Match shielding(fighter("A", shield), fighter("B", strong), false, false, 42);
    shielding.play({0, col, -1});
    shielding.play({0, col, -1});
    check(shielding.side(1).lane[col].broken && !shielding.side(1).lane[col + 2].broken, "Shield removes only facing blocks");
}

void spellsAndMeter()
{
    const Card attack{1, "Attack", 0, Effect::Strike, 30, 2, 10};
    const auto catalogue = initialCards();
    const auto spell = [&](Effect effect) {
        return *std::find_if(catalogue.begin(), catalogue.end(), [&](Card c) { return c.effect == effect; });
    };
    for (const auto effect : {Effect::Shift, Effect::Repair, Effect::Shorten, Effect::Steal,
                              Effect::Weaken, Effect::Copy, Effect::Conceal}) {
        Match game(fighter("A", spell(effect)), fighter("B", attack), false, true, 57);
        if (game.turn() == 1) check(game.play({0, freeColumn(game, 2), -1}), "Opponent's first move");
        const int gapA = game.side(0).gap;
        const int gapB = game.side(1).gap;
        check(game.play({0, -1, 1}), "Special plays without taking board space");
        check(game.lastPlay() && game.lastPlay()->effect == effect, "Instant spell reports its own sound event");
        if (effect == Effect::Shift) check(gapA != game.side(0).gap && gapB != game.side(1).gap, "Shift moves both gaps");
        if (effect == Effect::Repair) check(game.side(0).gap < 0 && game.side(1).gap < 0, "Repair clears both gaps");
        if (effect == Effect::Shorten) check(game.lastRound() == 3, "Shorten removes one future round");
        if (effect == Effect::Steal) check(game.side(0).hand.size() == 6 && game.side(1).hand.size() == 4, "Steal transfers a card and changes limits");
        if (effect == Effect::Copy) check(game.side(0).hand.size() == 6, "Copy adds a temporary draw slot");
        if (effect == Effect::Conceal) check(game.side(1).hideNext, "Conceal is queued for the next round");
        if (effect == Effect::Weaken) {
            const auto &hand = game.side(1).hand;
            check(std::count_if(hand.begin(), hand.end(), [&](const Card &c) { return c.power < attack.power; }) == 1,
                  "Weaken reduces one opposing power");
            check(std::count_if(hand.begin(), hand.end(), [&](const Card &c) { return c.damage < attack.damage; }) == 1,
                  "Weaken reduces one opposing damage");
        }
        finish(game);
    }

    Card weak = attack;
    weak.damage = 10;
    auto first = fighter("A", weak, 200, true);
    auto second = fighter("B", weak, 200, true);
    Match meter(first, second, false, true, 14);
    while (meter.phase() == Phase::Placement) {
        meter.computerMove();
        check(meter.lastPlay() && meter.lastPlay()->id == weak.id, "AI plays report the card sound");
    }
    while (meter.phase() == Phase::Timeline) meter.stepTimeline();
    check(meter.phase() == Phase::Strike, "A completed timeline opens strike timing");
    const int victim = 1 - meter.strikePlayer();
    const int health = meter.side(victim).hp;
    meter.resolveStrike(82);
    check(meter.side(victim).hp == health - 12 && meter.round() == 2, "A precise strike takes 12 HP");
    finish(meter);

    Match boss(first, Store::computer(5), true, false, 8);
    const auto before = boss.projectedDamage(1);
    check(before > 0 && boss.side(1).hand.empty(), "Boss predeploys cards");
    if (boss.turn() == 0) boss.computerMove();
    const auto lane = boss.side(1).lane;
    std::vector<std::pair<int, int>> powers;
    for (int i : {1, 5, 9, 13, 17}) powers.push_back({lane[i].tile, boss.tile(lane[i].tile).card.power});
    boss.computerMove();
    check(!boss.lastPlay(), "Boss reinforcement does not replay a card sound");
    check(std::count_if(powers.begin(), powers.end(), [&](auto entry) {
        return boss.tile(entry.first).card.power > entry.second;
    }) == 2, "Boss reinforces two survivor cards on its first turn");
    finish(boss);
}

Registration registration(const QString &name)
{
    return {name, name + " rider", name + "@example.com", "Relay!42", "Relay!42", 1, "Blue", "Blue"};
}

void accountAndProgression()
{
    QTemporaryDir directory;
    check(directory.isValid(), "Temporary data directory");
    const QString file = directory.filePath("players.json");
    QString a, b;
    {
        Store data(file);
        Captcha captcha{"6 + 2 = ?", 8};
        rejects([&]{ data.registerPlayer(registration("One"), captcha, "7"); }, "Wrong CAPTCHA is rejected");
        auto invalid = registration("One");
        invalid.password = invalid.confirmation = "weak";
        rejects([&]{ data.registerPlayer(invalid, captcha, "8"); }, "Weak password is rejected");
        a = data.registerPlayer(registration("One"), captcha, "8").id;
        b = data.registerPlayer(registration("Two"), captcha, "8").id;
        rejects([&]{ data.registerPlayer(registration("one"), captcha, "8"); }, "Duplicate user is rejected");
        check(data.player(a).deck.size() == 20 && data.player(a).owned.size() == 20, "Starter pack contains 20 unique cards");
        check(data.login("one", "Relay!42").id == a, "Login preserves account ID");
        check(data.recover("One", "blue", "NewPass!3", "NewPass!3").id == a, "Recovery resets password");
        data.changePassword(a, "NewPass!3", "Relay#42", "Relay#42", captcha, "8");
        data.editProfile(a, "One1", "First", "first@example.com");
        rejects([&]{ data.login("One1", "Wrong!Pass"); }, "Wrong login is rejected");
        check(data.waitSeconds("One1") > 0, "Wrong login has a countdown");
        rejects([&]{ data.login("One1", "Relay#42"); }, "Countdown applies to valid passwords");
        check(data.hasAdmin() == false, "Admin is opt-in");
        const auto admin = data.createAdmin("Admin!42");
        Card c{0, "Test Card", 0, Effect::Strike, 45, 2, 20, 40, 1, 10, 4};
        rejects([&]{ data.saveCard(a, c); }, "Player cannot change the catalogue");
        data.saveCard(admin.id, c);
        rejects([&]{ data.saveCard(admin.id, c); }, "Duplicate card names are rejected");
        c = data.card(200);
        data.buy(a, c.id);
        data.upgrade(a, c.id);
        check(data.ownedLevel(a, c.id) == 2, "Player can buy and upgrade");
        c.name = "Revised Card";
        data.saveCard(admin.id, c);
        check(data.card(c.id).name == c.name, "Admin edit is persisted");
        auto deck = data.fighter(a, 0, true).deck;
        std::vector<int> chosen;
        for (int i = 0; i < deckSize - 1; ++i) chosen.push_back(deck[i].id);
        chosen.push_back(c.id);
        data.setDeck(a, chosen);
        data.removeCard(admin.id, c.id);
        rejects([&]{ data.card(c.id); }, "Deleted card is unavailable");
        check(data.player(a).deck.size() == 20 && !data.player(a).deck.contains(c.id), "Deck repaired after catalogue deletion");

        const int before = data.player(a).coins;
        rejects([&]{ data.reserveWager(a, b, 100000); }, "Unaffordable wager is rejected");
        const auto ticket = data.reserveWager(a, b, 50);
        check(data.player(a).coins == before - 50, "Stake debited immediately");
        data.refundWager(ticket);
        data.refundWager(ticket);
        check(data.player(a).coins == before, "Refund is idempotent");
        Card powerful{1, "Powerful", 0, Effect::Strike, 90, 2, 45};
        Card weak{2, "Weak", 0, Effect::Strike, 10, 1, 1};
        const auto win = [&](const QString &first, const QString &second) {
            Match game(fighter(first, powerful, 200, true), fighter(second, weak, 80, true), false, false, 31);
            finish(game);
            check(game.winner() == 0, "Fixture winner");
            return game;
        };
        auto game = win("First", "Two");
        const auto reserved = data.reserveWager(a, b, 25);
        const auto reward = data.settle(game, a, b, "Coin wager", reserved);
        check(reward.reward[0].coins >= 25 && reward.reward[1].coins <= 0, "Stake reaches winner");
        rejects([&]{ data.settle(game, a, b, "Coin wager", reserved); }, "Wager cannot settle twice");
        check(data.history(a).front().result == "Victory" && data.history(b).front().result == "Defeat", "Both histories recorded");
        data.startCampaign(a, 2);
        data.settle(game, a, {}, "Solo campaign", {}, 1);
        check(data.player(a).stage == 2 && data.player(a).faction == 2, "Campaign checkpoint advances");
        const auto clanA = data.createClan(a, "Orange Clan");
        const auto clanB = data.createClan(b, "Blue Clan");
        check(clanA != clanB, "Clan codes are unique");
        data.startWar(a, clanB);
        const auto fixture = data.clanFixture(a);
        check(fixture.opponent == b, "Clan schedules opposing members");
        const auto clanReceipt = data.settle(game, a, b, "Clan war", {}, 0, fixture);
        check(!clanReceipt.clanStatus.isEmpty() && data.membership(a).value("wins") == 1, "Clan victory and reward settle");
        check(data.clanFixture(a).war.isEmpty(), "Finished clan fixtures cannot replay");
        data.reserveWager(a, b, 1);
        check(data.player(a).coins > 0, "Persistent interrupted stake exists");
        rejects([&]{ Store concurrent(file); }, "A second writer is locked out");
    }
    {
        Store reopened(file);
        check(reopened.player(a).stage == 2 && reopened.history(a).size() == 3, "Progress and history survive restart");
        check(reopened.waitSeconds("One1") > 0, "Lockout survives restart");
        QFile document(file);
        check(document.open(QIODevice::ReadOnly), "Stored JSON readable");
        const auto bytes = document.readAll();
        check(!bytes.contains("Relay#42") && !bytes.contains("Admin!42"), "Credential plaintext is absent");
        check(bytes.contains("\"wagers\":{}"), "Interrupted stake is refunded after restart");
    }
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    try {
        boardAndCombat();
        spellsAndMeter();
        accountAndProgression();
        std::cout << "Core fixtures passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
