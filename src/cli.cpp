#include "store.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace relay::terminal {
struct EndOfInput {};

class InputEcho {
public:
    explicit InputEcho(bool hide)
    {
        if (!hide) return;
#ifdef _WIN32
        handle_ = GetStdHandle(STD_INPUT_HANDLE);
        changed_ = GetConsoleMode(handle_, &before_) && SetConsoleMode(handle_, before_ & ~ENABLE_ECHO_INPUT);
#else
        if (tcgetattr(STDIN_FILENO, &before_) == 0) {
            auto current = before_;
            current.c_lflag &= ~ECHO;
            changed_ = tcsetattr(STDIN_FILENO, TCSANOW, &current) == 0;
        }
#endif
    }

    ~InputEcho()
    {
        if (!changed_) return;
#ifdef _WIN32
        SetConsoleMode(handle_, before_);
#else
        tcsetattr(STDIN_FILENO, TCSANOW, &before_);
#endif
    }

    bool changed() const { return changed_; }

private:
    bool changed_ = false;
#ifdef _WIN32
    HANDLE handle_{};
    DWORD before_{};
#else
    termios before_{};
#endif
};

class Terminal {
public:
    explicit Terminal(Store &store) : store_(store) {}
    void run();
    void adminSetup();

private:
    Store &store_;
    QTextStream out_{stdout};
    QString session_;

    void print(const QString &line = {});
    QString ask(const QString &prompt, bool secret = false);
    int integer(const QString &prompt, int minimum, int maximum);
    bool confirm(const QString &prompt);
    QString solve(Captcha &captcha);
    void signup();
    void login();
    void recover();
    void home();
    void profile();
    void history();
    void shop();
    void deck();
    void admin();
    Card cardForm(Card card);
    int character(const QString &person);
    void local(bool wager, ClanFixture fixture = {});
    void solo();
    void clans();
    bool battle(Match &match);
    void printBoard(const Match &match);
    void printReceipt(const MatchReceipt &receipt, const QString &opponent);
};

void Terminal::print(const QString &line) { out_ << line << Qt::endl; }

QString Terminal::ask(const QString &prompt, bool secret)
{
    out_ << prompt << " " << Qt::flush;
    InputEcho echo(secret);
    std::string line;
    if (!std::getline(std::cin, line)) throw EndOfInput{};
    if (echo.changed()) print();
    return QString::fromUtf8(line.c_str(), qsizetype(line.size()));
}

int Terminal::integer(const QString &prompt, int minimum, int maximum)
{
    const auto text = ask(prompt);
    bool ok = false;
    const int n = text.trimmed().toInt(&ok);
    if (!ok || n < minimum || n > maximum)
        throw RuleError(QString("Enter a number from %1 to %2.").arg(minimum).arg(maximum));
    return n;
}

bool Terminal::confirm(const QString &prompt) { return ask(prompt + " [y/N]").trimmed().toLower() == "y"; }

QString Terminal::solve(Captcha &captcha)
{
    for (;;) {
        captcha = Captcha::generate();
        const auto answer = ask("CAPTCHA " + captcha.question);
        try { captcha.verify(answer); return answer; }
        catch (const RuleError &e) { print(QString::fromUtf8(e.what())); }
    }
}

void Terminal::signup()
{
    Registration form;
    form.username = ask("Username:").trimmed();
    form.nickname = ask("Nickname:");
    form.email = ask("Email:").trimmed();
    form.password = ask("Password (or type random):", true);
    if (form.password == "random") {
        form.password = Store::randomPassword();
        print("Generated password: " + form.password);
    }
    form.confirmation = ask("Retype password:", true);
    for (int i = 0; i < Store::questions().size(); ++i)
        print(QString("%1. %2").arg(i + 1).arg(Store::questions().at(i)));
    form.question = integer("Recovery question:", 1, int(Store::questions().size())) - 1;
    form.answer = ask("Answer:", true);
    form.answerConfirmation = ask("Retype answer:", true);
    auto captcha = Captcha::generate();
    const auto response = solve(captcha);
    session_ = store_.registerPlayer(form, captcha, response).id;
    print("Account created. Your starter pack contains 20 cards.");
}

void Terminal::login()
{
    const auto name = ask("Username:").trimmed();
    session_ = store_.login(name, ask("Password:", true)).id;
}
void Terminal::recover()
{
    const auto name = ask("Username:").trimmed();
    const auto answer = ask(store_.questionFor(name), true);
    const auto password = ask("New password:", true);
    session_ = store_.recover(name, answer, password, ask("Retype new password:", true)).id;
    print("Password updated.");
}
void Terminal::adminSetup()
{
    if (store_.hasAdmin()) throw RuleError("An administrator already exists.");
    const auto password = ask("New admin password:", true);
    if (password != ask("Retype password:", true)) throw RuleError("Password confirmation does not match.");
    store_.createAdmin(password);
    print("Administrator created. Log in using username admin.");
}

void Terminal::run()
{
    print("Circuit Relay · terminal edition");
    for (;;) {
        try {
            if (session_.isEmpty()) {
                const auto cmd = ask("\nlogin / signup / recover / quit >").trimmed().toLower();
                if (cmd == "quit") return;
                if (cmd == "login") login();
                else if (cmd == "signup") signup();
                else if (cmd == "recover") recover();
                else print("Choose a listed command.");
            } else if (store_.player(session_).admin) {
                admin();
            } else {
                home();
            }
        } catch (const RuleError &error) {
            print(QString::fromUtf8(error.what()));
        }
    }
}

void Terminal::home()
{
    const auto p = store_.player(session_);
    print(QString("\n%1 | Level %2 | %3/%4 XP | %5 HP | %6 coins")
        .arg(p.nickname).arg(p.level).arg(p.xp).arg(xpTarget(p.level)).arg(maxHp(p.level)).arg(p.coins));
    const auto cmd = ask("duel / wager / solo / clans / cards / shop / deck / history / profile / logout >").trimmed().toLower();
    if (cmd == "logout") session_.clear();
    else if (cmd == "profile") profile();
    else if (cmd == "history") history();
    else if (cmd == "shop") shop();
    else if (cmd == "deck") deck();
    else if (cmd == "duel") local(false);
    else if (cmd == "wager") local(true);
    else if (cmd == "solo") solo();
    else if (cmd == "clans") clans();
    else if (cmd == "cards") {
        for (const auto &c : store_.catalog()) {
            const int level = store_.ownedLevel(session_, c.id);
            if (level) print(QString("#%1 · Level %2 · %3").arg(c.id).arg(level).arg(cardText(withLevel(c, level))));
        }
    } else print("Choose a listed command.");
}

void Terminal::profile()
{
    const auto p = store_.player(session_);
    print(QString("%1 (%2), %3\nRecovery question: %4").arg(p.nickname, p.username, p.email, Store::questions().at(p.question)));
    const auto cmd = ask("edit / password / back >").trimmed().toLower();
    if (cmd == "edit") {
        auto username = ask("New username (Enter to keep):").trimmed();
        auto nickname = ask("New nickname (Enter to keep):");
        auto email = ask("New email (Enter to keep):").trimmed();
        store_.editProfile(session_, username.isEmpty() ? p.username : username,
                           nickname.isEmpty() ? p.nickname : nickname, email.isEmpty() ? p.email : email);
        print("Profile saved.");
    } else if (cmd == "password") {
        const auto previous = ask("Current password:", true);
        const auto password = ask("New password:", true);
        const auto confirmation = ask("Retype new password:", true);
        auto captcha = Captcha::generate();
        const auto response = solve(captcha);
        store_.changePassword(session_, previous, password, confirmation, captcha, response);
        print("Password changed.");
    }
}

void Terminal::history()
{
    int page = 1;
    int sort = 0;
    bool descending = true;
    for (;;) {
        const auto all = store_.history(session_, sort, descending);
        const int pages = std::max(1, (int(all.size()) + 9) / 10);
        page = std::clamp(page, 1, pages);
        print(QString("\nHistory page %1/%2 · %3 matches").arg(page).arg(pages).arg(all.size()));
        for (int i = (page - 1) * 10; i < std::min(int(all.size()), page * 10); ++i) {
            const auto &h = all[i];
            print(QString("%1 | %2 | %3 (Lv %4) | %5 | %6 XP | %7 coins")
                .arg(QDateTime::fromString(h.date, Qt::ISODateWithMs).toLocalTime().toString("yyyy-MM-dd HH:mm"),
                     h.result, h.opponent).arg(h.opponentLevel).arg(h.mode).arg(h.xp).arg(h.coins));
        }
        const auto cmd = ask("next / previous / page / sort / back >").trimmed().toLower();
        if (cmd == "back") return;
        if (cmd == "next") ++page;
        if (cmd == "previous") --page;
        if (cmd == "page") page = integer("Page number:", 1, pages);
        if (cmd == "sort") {
            sort = integer("0 date · 1 result · 2 opponent · 3 opponent level:", 0, 3);
            descending = integer("0 ascending · 1 descending:", 0, 1) != 0;
            page = 1;
        }
    }
}

void Terminal::shop()
{
    for (;;) {
        const auto p = store_.player(session_);
        print(QString("Available coins: %1").arg(p.coins));
        for (const auto &c : store_.catalog()) {
            const int level = p.owned.value(QString::number(c.id)).toInt();
            QString status = level ? QString("Lv %1").arg(level) : QString("%1 coins").arg(c.price);
            if (level > 0 && level < maxCardLevel && (c.effect == Effect::Strike || c.effect == Effect::Heal)) {
                const auto next = withLevel(c, level + 1);
                status += QString(" · Upgrade %1 coins at player Lv %2 → %3 power, %4 damage / heal")
                    .arg(upgradePrice(c, level)).arg(requiredLevel(c, level)).arg(next.power).arg(next.damage);
            }
            print(QString("#%1 %2 · %3").arg(c.id).arg(cardText(withLevel(c, level)), status));
        }
        const auto cmd = ask("buy / upgrade / back >").trimmed().toLower();
        if (cmd == "back") return;
        if (cmd == "buy" || cmd == "upgrade") {
            const int id = integer("Card ID:", 1, 1000000000);
            if (cmd == "buy") store_.buy(session_, id);
            else store_.upgrade(session_, id);
            print("Collection updated.");
        }
    }
}

void Terminal::deck()
{
    const auto p = store_.player(session_);
    QStringList active;
    for (const auto &value : p.deck) active.append(QString::number(value.toInt()));
    print("Current deck: " + active.join(" "));
    for (const auto &c : store_.catalog())
        if (p.owned.contains(QString::number(c.id))) print(QString("%1 · %2 · %3").arg(c.id).arg(c.name, effectName(c.effect)));
    const auto ids = ask("Enter 20 distinct IDs separated by spaces, or back:").trimmed();
    if (ids == "back") return;
    std::vector<int> chosen;
    for (const auto &piece : ids.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
        bool ok = false;
        int n = piece.toInt(&ok);
        if (!ok) throw RuleError("Use numeric card IDs.");
        chosen.push_back(n);
    }
    store_.setDeck(session_, chosen);
    print("Deck saved.");
}

Card Terminal::cardForm(Card c)
{
    const auto name = ask(QString("Card name [%1]:").arg(c.name)).trimmed();
    if (!name.isEmpty()) c.name = name;
    c.faction = character(c.name);
    if (c.effect == Effect::Strike) c.power = integer("Power:", 10, 100);
    if (occupiesLane(c.effect)) c.length = integer("Duration:", 1, 5);
    if (c.effect == Effect::Strike || c.effect == Effect::Heal) c.damage = integer("Damage / healing:", 10, 50);
    c.price = integer("Price:", 1, 100000);
    c.unlock = integer("Minimum level for upgrade:", 1, 100);
    c.upgrade = integer("Base upgrade price:", 1, 100000);
    c.art = integer("Artwork 1 diamond, 2 rails, 3 shield, 4 orbit, 5 peaks, 6 rings:", 1, 6) - 1;
    return c;
}

void Terminal::admin()
{
    const auto cmd = ask("\nlist / add / edit / delete / players / logout >").trimmed().toLower();
    if (cmd == "logout") { session_.clear(); return; }
    if (cmd == "list") {
        for (const auto &c : store_.catalog()) print(QString("#%1 · %2").arg(c.id).arg(cardText(c)));
    } else if (cmd == "players") {
        for (const auto &p : store_.players())
            print(QString("%1 · %2 · Level %3 · %4 coins").arg(p.username, p.nickname).arg(p.level).arg(p.coins));
    } else if (cmd == "add" || cmd == "edit") {
        const auto previous = cmd == "edit" ? store_.card(integer("Card ID:", 1, 1000000000)) : Card{};
        if (previous.id > 0) print(cardText(previous));
        const auto card = cardForm(previous);
        if (confirm("Save card?")) { store_.saveCard(session_, card); print("Card saved."); }
    } else if (cmd == "delete") {
        const auto c = store_.card(integer("Card ID:", 1, 1000000000));
        if (confirm("Delete " + c.name + "?")) { store_.removeCard(session_, c.id); print("Card deleted."); }
    }
}

int Terminal::character(const QString &person)
{
    print(QString("%1 · 1 %2 / 2 %3 / 3 %4 / 4 %5")
        .arg(person, factions[0], factions[1], factions[2], factions[3]));
    return integer("Character:", 1, 4) - 1;
}

void Terminal::printBoard(const Match &match)
{
    print(QString("\nRound %1/%2").arg(match.round()).arg(match.lastRound()));
    QString index = " BLOCK";
    for (int i = 0; i < laneSize; ++i) index += QString("%1").arg(i + 1, 7);
    print(index);
    for (int p = 0; p < 2; ++p) {
        const auto &side = match.side(p);
        print(QString("%1 · %2 · HP %3/%4 · Projected damage %5 · Plays left %6")
            .arg(side.fighter.name, factions[side.fighter.faction]).arg(side.hp).arg(side.fighter.maxHealth)
            .arg(match.projectedDamage(p)).arg(turnsPerRound - side.plays));
        QString row = QString("Lane %1").arg(p + 1);
        for (int col = 0; col < laneSize; ++col) {
            const auto &cell = side.lane[col];
            const bool hidden = match.boss() && p == 1;
            const auto token = cell.tile < 0 ? (col == side.gap ? "X" : ".") : cell.broken ? "0/0" :
                QString("%1/%2").arg(match.tile(cell.tile).card.power).arg(hidden ? "?" : QString::number(cell.damage));
            row += token.rightJustified(7);
        }
        print(row);
    }
}

bool Terminal::battle(Match &match)
{
    while (match.phase() != Phase::Finished) {
        if (match.phase() == Phase::Timeline) {
            match.stepTimeline();
            print(match.message());
            print(QString("HP %1 / %2 · Projected damage %3 / %4").arg(match.side(0).hp).arg(match.side(1).hp)
                .arg(match.projectedDamage(0)).arg(match.projectedDamage(1)));
            continue;
        }
        if (match.side(match.turn()).fighter.computer) {
            match.computerMove();
            print(match.message());
            continue;
        }
        printBoard(match);
        const auto &self = match.side(match.turn());
        print(self.fighter.name + " to play.");
        for (int i = 0; i < int(self.hand.size()); ++i)
            print(QString("%1. %2").arg(i + 1).arg(self.hidden ? "Concealed card" : cardText(self.hand[i])));
        auto args = ask("play CARD BLOCK / cast CARD [COPY_TARGET] / inspect PLAYER BLOCK / pass / exit >")
            .split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (args.isEmpty()) continue;
        const auto cmd = args.first().toLower();
        const auto checkedNumber = [&args](int i) {
            bool ok = false;
            const int n = args.value(i).toInt(&ok);
            return ok && n > 0 ? n - 1 : -1;
        };
        if (cmd == "exit") {
            if (confirm("Leave battle?")) return false;
        } else if (cmd == "pass") {
            if (!match.pass()) print("You still have a legal move.");
        } else if (cmd == "inspect") {
            const int side = checkedNumber(1), col = checkedNumber(2);
            if (side < 0 || side > 1 || col < 0 || col >= laneSize) { print("Use player 1 or 2 and block 1–21."); continue; }
            const auto &cell = match.side(side).lane[col];
            print(cell.tile < 0 ? "No card on that block." : cardText(match.tile(cell.tile).card, match.boss() && side == 1));
        } else if (cmd == "play" || cmd == "cast") {
            const int index = checkedNumber(1);
            const int target = checkedNumber(2);
            match.play({index, cmd == "play" ? target : -1, cmd == "cast" ? target : -1});
            print(match.message());
        }
    }
    print(match.message());
    return true;
}

void Terminal::printReceipt(const MatchReceipt &receipt, const QString &opponent)
{
    const std::array<QString, 2> players{session_, opponent};
    for (int i = 0; i < int(players.size()); ++i) {
        if (players[i].isEmpty()) continue;
        const auto p = store_.player(players[i]);
        const auto &r = receipt.reward[i];
        print(QString("%1 · Level %2 · %3/%4 XP · Earned %5 XP · Net %6 coins")
            .arg(p.nickname).arg(p.level).arg(p.xp).arg(xpTarget(p.level)).arg(r.xp).arg(r.coins));
        if (r.levelUps > 0) print("Congratulations! You leveled up and earned bonus coins.");
        if (r.upgraded > 0) print("A played card gained one level.");
    }
    if (!receipt.clanStatus.isEmpty()) print(receipt.clanStatus);
}

void Terminal::local(bool wager, ClanFixture fixture)
{
    const auto first = store_.player(session_);
    const auto name = fixture.opponent.isEmpty() ? ask("Second player's username:").trimmed()
                                                : store_.player(fixture.opponent).username;
    const auto opponent = store_.login(name, ask("Password for " + name + ":", true));
    if (opponent.id == session_ || opponent.admin || (!fixture.opponent.isEmpty() && fixture.opponent != opponent.id))
        throw RuleError("Use the scheduled second player's account.");
    const int firstCharacter = character(first.nickname);
    const int secondCharacter = character(opponent.nickname);
    Match match(store_.fighter(first.id, firstCharacter, true), store_.fighter(opponent.id, secondCharacter, true), false, false);
    QString ticket;
    if (wager) ticket = store_.reserveWager(first.id, opponent.id, integer("Equal stake per player:", 1, 1000000));
    try {
        if (!battle(match)) { store_.refundWager(ticket); return; }
        printReceipt(store_.settle(match, first.id, opponent.id, wager ? "Coin wager" :
                                   fixture.war.isEmpty() ? "Local duel" : "Clan war", ticket, 0, fixture), opponent.id);
    } catch (...) {
        store_.refundWager(ticket);
        throw;
    }
}

void Terminal::solo()
{
    auto p = store_.player(session_);
    const auto cmd = ask("new / continue / back >").trimmed().toLower();
    if (cmd == "back") return;
    if (cmd == "new") {
        if (p.stage && !confirm("Replace saved campaign?")) return;
        store_.startCampaign(session_, character(p.nickname));
        p = store_.player(session_);
    } else if (cmd != "continue") return;
    if (p.stage < 1 || p.stage > 5) throw RuleError("Start a new campaign.");
    for (int i = 0; i < int(stages.size()); ++i)
        print(QString("%1. %2 · %3").arg(i + 1).arg(stages[i], i + 1 < p.stage ? "Cleared" : i + 1 == p.stage ? "Current" : "Locked"));
    if (!confirm("Play current stage?")) return;
    Match game(store_.fighter(session_, p.faction, true), Store::computer(p.stage), p.stage == 5, false);
    if (battle(game)) printReceipt(store_.settle(game, session_, {}, "Solo campaign", {}, p.stage), {});
}

void Terminal::clans()
{
    const auto clan = store_.membership(session_);
    if (!clan.isEmpty()) {
        print(QString("%1 · Code %2 · %3 members · %4 wins / %5 losses · %6 points")
            .arg(clan.value("name").toString(), clan.value("code").toString()).arg(clan.value("members").toArray().size())
            .arg(clan.value("wins").toInt()).arg(clan.value("losses").toInt()).arg(clan.value("points").toInt()));
        const auto fixture = store_.clanFixture(session_);
        if (!fixture.war.isEmpty()) print("Scheduled opponent: " + store_.player(fixture.opponent).nickname);
    }
    const auto cmd = ask("list / create / join / start-war / play-war / back >").trimmed().toLower();
    if (cmd == "list") {
        for (const auto &value : store_.clans()) {
            const auto item = value.toObject();
            print(item.value("code").toString() + " · " + item.value("name").toString());
        }
    } else if (cmd == "create") {
        print("Clan code: " + store_.createClan(session_, ask("Clan name (100 coins):")));
    } else if (cmd == "join") {
        store_.joinClan(session_, ask("Clan code:").trimmed());
        print("Clan joined.");
    } else if (cmd == "start-war") {
        store_.startWar(session_, ask("Challenged clan code:").trimmed());
        print("Fixtures scheduled.");
    } else if (cmd == "play-war") {
        const auto fixture = store_.clanFixture(session_);
        if (fixture.war.isEmpty()) throw RuleError("You have no remaining clan fixture.");
        local(false, fixture);
    }
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName("CircuitRelay");
    QCoreApplication::setApplicationName("CircuitRelay");
    try {
        const auto args = app.arguments();
        QTextStream output(stdout);
        if (args.size() == 2 && args.at(1) == "--help") {
            output << "circuit_relay_cli [--init-admin]\n" << Qt::flush;
            return 0;
        }
        if (args.size() > 2 || (args.size() == 2 && args.at(1) != "--init-admin")) {
            output << "Unknown option. Use --help.\n" << Qt::flush;
            return 2;
        }
        relay::Store store(relay::Store::defaultPath());
        relay::terminal::Terminal terminal(store);
        if (args.size() == 2) terminal.adminSetup();
        else terminal.run();
        return 0;
    } catch (const relay::terminal::EndOfInput &) {
        return 0;
    } catch (const std::exception &error) {
        QTextStream(stderr) << error.what() << Qt::endl;
        return 1;
    }
}
