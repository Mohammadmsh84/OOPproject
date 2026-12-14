#include "store.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>
#include <tuple>

namespace relay {
namespace {
QString key(int n) { return QString::number(n); }
QString uuid() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
int number(const QJsonObject &obj, const QString &name, int fallback = 0)
{
    return obj.value(name).toInt(fallback);
}
int randomInt(int max) { return QRandomGenerator::system()->bounded(max); }
qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

void require(bool condition, const QString &message)
{
    if (!condition) throw RuleError(message);
}

QByteArray digest(const QString &secret, const QByteArray &salt)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, secret.toUtf8(), salt, 120000, 32);
}

QJsonObject secretRecord(const QString &secret)
{
    QByteArray salt(16, 0);
    for (char &c : salt) c = char(randomInt(256));
    return {{"salt", QString::fromLatin1(salt.toHex())}, {"hash", QString::fromLatin1(digest(secret, salt).toHex())}};
}

bool verifies(const QJsonValue &record, const QString &candidate)
{
    const auto obj = record.toObject();
    const QByteArray salt = QByteArray::fromHex(obj.value("salt").toString().toLatin1());
    const QByteArray expected = QByteArray::fromHex(obj.value("hash").toString().toLatin1());
    if (salt.size() != 16 || expected.size() != 32 || candidate.size() > 256) return false;
    const auto actual = digest(candidate, salt);
    unsigned difference = 0;
    for (int i = 0; i < expected.size(); ++i) difference |= unsigned(expected[i] ^ actual[i]);
    return difference == 0;
}

void changeBalance(QJsonObject &account, int amount)
{
    require(qint64(number(account, "coins")) + amount >= 0 &&
            qint64(number(account, "coins")) + amount <= 1000000000, "Invalid coin balance.");
    account["coins"] = number(account, "coins") + amount;
}

QJsonObject packCard(const Card &c)
{
    return {{"name", c.name}, {"faction", c.faction}, {"effect", int(c.effect)}, {"power", c.power},
            {"length", c.length}, {"damage", c.damage}, {"price", c.price}, {"unlock", c.unlock},
            {"upgrade", c.upgrade}, {"art", c.art}};
}

Card unpackCard(int id, const QJsonObject &obj)
{
    return {id, obj.value("name").toString(), number(obj, "faction"), Effect(number(obj, "effect")),
            number(obj, "power"), number(obj, "length"), number(obj, "damage"), number(obj, "price"),
            number(obj, "unlock"), number(obj, "upgrade"), number(obj, "art")};
}

QJsonObject defaultAccount(const QString &username, const QString &password)
{
    return {{"username", username}, {"password", secretRecord(password)}, {"level", 1},
            {"xp", 0}, {"coins", 400}, {"stage", 0}, {"faction", 0}, {"fails", 0}};
}

void validateConfirmation(const QString &password, const QString &confirmation)
{
    Store::validatePassword(password);
    require(password == confirmation, "Password confirmation does not match.");
}

void awardXp(QJsonObject &data, Reward &reward)
{
    int xp = number(data, "xp") + reward.xp;
    int level = number(data, "level", 1);
    while (xp >= xpTarget(level)) {
        xp -= xpTarget(level);
        ++level;
        ++reward.levelUps;
        reward.coins += level * 20;
    }
    data["xp"] = xp;
    data["level"] = level;
}

QJsonObject memberClan(const QJsonObject &clans, const QString &id)
{
    for (auto it = clans.begin(); it != clans.end(); ++it) {
        const auto clan = it.value().toObject();
        if (clan.value("members").toArray().contains(id)) return clan;
    }
    return {};
}

bool includesClan(const QJsonObject &war, const QString &code)
{
    return war.value("left").toString() == code || war.value("right").toString() == code;
}
}

Captcha Captcha::generate()
{
    const int a = randomInt(17) + 2;
    const int b = randomInt(8) + 2;
    switch (randomInt(3)) {
    case 0: return {QString("%1 + %2 = ?").arg(a).arg(b), a + b};
    case 1: return {QString("%1 × %2 = ?").arg(a).arg(b), a * b};
    default: return {QString("%1 − %2 = ?").arg(a + b).arg(b), a};
    }
}

void Captcha::verify(const QString &input) const
{
    bool parsed = false;
    const int value = input.trimmed().toInt(&parsed);
    require(parsed && value == answer, "CAPTCHA answer is incorrect.");
}

QString Store::defaultPath()
{
    const QString override = qEnvironmentVariable("CIRCUIT_RELAY_DATA");
    return override.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/players.json"
                              : QFileInfo(override).absoluteFilePath();
}

Store::Store(QString file) : file_(QFileInfo(file).absoluteFilePath())
{
    require(QDir().mkpath(QFileInfo(file_).absolutePath()), "Cannot create the player data directory.");
    lock_ = std::make_unique<QLockFile>(file_ + ".lock");
    lock_->setStaleLockTime(0);
    require(lock_->tryLock(0), "Player data is in use. Close the other application window or terminal.");
    QFile input(file_);
    if (input.exists()) {
        require(input.open(QIODevice::ReadOnly), "Cannot read player data.");
        QJsonParseError error{};
        const auto doc = QJsonDocument::fromJson(input.readAll(), &error);
        require(error.error == QJsonParseError::NoError && doc.isObject(), "Player data is invalid.");
        root_ = doc.object();
        require(number(root_, "schema") == 1, "Unsupported player data version.");
    } else {
        QJsonObject cards;
        for (const auto &card : initialCards()) cards.insert(key(card.id), packCard(card));
        commit({{"schema", 1}, {"users", QJsonObject{}}, {"cards", cards}, {"nextCard", 200},
                {"clans", QJsonObject{}}, {"wars", QJsonObject{}}, {"wagers", QJsonObject{}}});
    }
    const auto wagers = root_.value("wagers").toObject();
    for (auto it = wagers.begin(); it != wagers.end(); ++it) refundWager(it.key());
}

void Store::commit(QJsonObject state)
{
    QSaveFile file(file_);
    require(file.open(QIODevice::WriteOnly), "Cannot open player data for saving.");
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    const QByteArray bytes = QJsonDocument(state).toJson(QJsonDocument::Compact);
    require(file.write(bytes) == bytes.size() && file.commit(), "Cannot save player data.");
    root_ = std::move(state);
}

const QStringList &Store::questions()
{
    static const QStringList list{"What is your father's name?", "What is your favourite color?",
                                  "What was the name of your first pet?"};
    return list;
}

QString Store::randomPassword()
{
    static const QString alphabet = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789!@#%";
    QString password = "aB7!";
    for (int i = 0; i < 12; ++i) password += alphabet.at(randomInt(int(alphabet.size())));
    for (int i = int(password.size()) - 1; i > 0; --i) {
        const int j = randomInt(i + 1);
        const QChar tmp = password.at(i);
        password[i] = password.at(j);
        password[j] = tmp;
    }
    return password;
}

void Store::validatePassword(const QString &password)
{
    require(password.size() >= 8 && password.size() <= 256, "Password must be 8–256 characters long.");
    require(password.contains(QRegularExpression("[a-z]")) &&
            password.contains(QRegularExpression("[A-Z]")) &&
            password.contains(QRegularExpression("[^\\p{L}\\p{N}\\s]")),
            "Password needs an English uppercase letter, a lowercase letter, and a symbol.");
}

QString Store::userId(const QString &username) const
{
    const auto users = root_.value("users").toObject();
    for (auto it = users.begin(); it != users.end(); ++it)
        if (it.value().toObject().value("username").toString().compare(username, Qt::CaseInsensitive) == 0)
            return it.key();
    return {};
}

QJsonObject Store::account(const QString &id) const
{
    const auto result = root_.value("users").toObject().value(id).toObject();
    require(!result.isEmpty(), "Unknown player.");
    return result;
}

Player Store::unpack(const QString &id, const QJsonObject &d)
{
    return {id, d.value("username").toString(), d.value("nickname").toString(), d.value("email").toString(),
            number(d, "question"), number(d, "level", 1), number(d, "xp"), number(d, "coins"),
            number(d, "stage"), number(d, "faction"), d.value("admin").toBool(),
            d.value("owned").toObject(), d.value("deck").toArray()};
}

Player Store::player(const QString &id) const { return unpack(id, account(id)); }

std::vector<Player> Store::players() const
{
    std::vector<Player> result;
    const auto users = root_.value("users").toObject();
    for (auto it = users.begin(); it != users.end(); ++it) {
        const auto p = unpack(it.key(), it.value().toObject());
        if (!p.admin) result.push_back(p);
    }
    std::sort(result.begin(), result.end(), [](const Player &a, const Player &b) { return a.username < b.username; });
    return result;
}

void Store::checkIdentity(const QString &username, const QString &nickname, const QString &email,
                          const QString &excluding) const
{
    require(!username.isEmpty() && !nickname.trimmed().isEmpty() && !email.isEmpty(), "Complete every profile field.");
    require(QRegularExpression("^[A-Za-z0-9_]{1,32}$").match(username).hasMatch(), "Use 1–32 letters, digits or underscores for the username.");
    const auto id = userId(username);
    require((id.isEmpty() || id == excluding) && username.compare("admin", Qt::CaseInsensitive) != 0,
            "That username is already in use.");
    require(nickname.size() <= 48, "Nickname must have at most 48 characters.");
    require(email.size() <= 160 && QRegularExpression(
                "^[A-Za-z0-9.!#$%&'*+/=?^_`{|}~-]+@[A-Za-z0-9-]+(?:\\.[A-Za-z0-9-]+)*\\.com$",
                QRegularExpression::CaseInsensitiveOption).match(email).hasMatch(), "Enter an email such as player@example.com.");
}

Player Store::registerPlayer(const Registration &f, const Captcha &captcha, const QString &input)
{
    checkIdentity(f.username, f.nickname, f.email);
    validateConfirmation(f.password, f.confirmation);
    require(f.question >= 0 && f.question < questions().size(), "Select a recovery question.");
    require(!f.answer.trimmed().isEmpty() && f.answer.size() <= 256, "Enter a recovery answer.");
    require(f.answer.trimmed() == f.answerConfirmation.trimmed(), "Recovery answers do not match.");
    captcha.verify(input);

    auto data = defaultAccount(f.username, f.password);
    data["nickname"] = f.nickname.trimmed();
    data["email"] = f.email;
    data["question"] = f.question;
    data["answer"] = secretRecord(f.answer.trimmed().toCaseFolded());
    auto pool = catalog();
    std::shuffle(pool.begin(), pool.end(), *QRandomGenerator::system());
    QJsonObject owned;
    QJsonArray deck;
    int special = 0;
    for (const auto &card : pool) {
        if (isPhaseOneSpell(card.effect)) continue;
        if (card.effect != Effect::Strike && special >= 5) continue;
        if (card.effect != Effect::Strike) ++special;
        owned[key(card.id)] = 1;
        deck.append(card.id);
        if (deck.size() == deckSize) break;
    }
    require(deck.size() == deckSize, "The catalogue needs 20 eligible cards for starter packs.");
    data["owned"] = owned;
    data["deck"] = deck;
    const auto id = uuid();
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
    return unpack(id, data);
}

bool Store::hasAdmin() const { return !userId("admin").isEmpty(); }

Player Store::createAdmin(const QString &password)
{
    require(!hasAdmin(), "An administrator already exists.");
    validatePassword(password);
    auto data = defaultAccount("admin", password);
    data["admin"] = true;
    data["nickname"] = "Administrator";
    const auto id = uuid();
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
    return unpack(id, data);
}

int Store::waitSeconds(const QString &username) const
{
    const auto id = userId(username);
    if (id.isEmpty()) return 0;
    const auto data = account(id);
    return int(std::max<qint64>(0, (qint64(data.value("until").toDouble()) - nowMs() + 999) / 1000));
}

Player Store::login(const QString &username, const QString &password)
{
    const auto id = userId(username);
    require(!id.isEmpty(), "Username does not exist.");
    const int wait = waitSeconds(username);
    require(wait == 0, QString("Try again in %1 seconds.").arg(wait));
    auto data = account(id);
    const bool match = verifies(data.value("password"), password);
    const int failures = match ? 0 : std::min(number(data, "fails") + 1, 120);
    data["fails"] = failures;
    data["until"] = match ? 0.0 : double(nowMs() + failures * 5000);
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
    require(match, QString("Password is incorrect. Try again in %1 seconds.").arg(failures * 5));
    return unpack(id, data);
}

QString Store::questionFor(const QString &username) const
{
    const auto id = userId(username);
    require(!id.isEmpty() && !player(id).admin, "No recovery question is available for that username.");
    return questions().at(player(id).question);
}

Player Store::recover(const QString &username, const QString &answer, const QString &password,
                      const QString &confirmation)
{
    questionFor(username);
    const int wait = waitSeconds(username);
    require(wait == 0, QString("Try again in %1 seconds.").arg(wait));
    validateConfirmation(password, confirmation);
    const auto id = userId(username);
    auto data = account(id);
    if (!verifies(data.value("answer"), answer.trimmed().toCaseFolded())) {
        const int failed = std::min(number(data, "fails") + 1, 120);
        data["fails"] = failed;
        data["until"] = double(nowMs() + failed * 5000);
        auto state = root_;
        auto users = state.value("users").toObject();
        users[id] = data;
        state["users"] = users;
        commit(state);
        throw RuleError(QString("Recovery answer is incorrect. Try again in %1 seconds.").arg(failed * 5));
    }
    data["password"] = secretRecord(password);
    data["fails"] = 0;
    data["until"] = 0;
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
    return unpack(id, data);
}

void Store::editProfile(const QString &id, const QString &username, const QString &nickname, const QString &email)
{
    checkIdentity(username, nickname, email, id);
    auto data = account(id);
    data["username"] = username;
    data["nickname"] = nickname.trimmed();
    data["email"] = email;
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
}

void Store::changePassword(const QString &id, const QString &previous, const QString &password,
                           const QString &confirmation, const Captcha &captcha, const QString &input)
{
    auto data = account(id);
    require(verifies(data.value("password"), previous), "Current password is incorrect.");
    require(previous != password, "Choose a new password.");
    validateConfirmation(password, confirmation);
    captcha.verify(input);
    data["password"] = secretRecord(password);
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
}

std::vector<Card> Store::catalog() const
{
    std::vector<Card> result;
    const auto cards = root_.value("cards").toObject();
    for (auto it = cards.begin(); it != cards.end(); ++it)
        result.push_back(unpackCard(it.key().toInt(), it.value().toObject()));
    std::sort(result.begin(), result.end(), [](const Card &a, const Card &b) { return a.id < b.id; });
    return result;
}

Card Store::card(int id) const
{
    const auto data = root_.value("cards").toObject().value(key(id)).toObject();
    require(!data.isEmpty(), "That card is unavailable.");
    return unpackCard(id, data);
}

void Store::requireAdmin(const QString &id) const { require(player(id).admin, "Administrator access is required."); }

void Store::saveCard(const QString &admin, Card c)
{
    requireAdmin(admin);
    c.name = c.name.trimmed();
    require(!c.name.isEmpty() && c.name.size() <= 36, "Enter a card name up to 36 characters.");
    require(c.faction >= 0 && c.faction < int(factions.size()) && c.art >= 0 && c.art < 6, "Invalid faction or artwork.");
    require(c.price > 0 && c.price <= 100000 && c.unlock >= 1 && c.unlock <= 100 &&
            c.upgrade > 0 && c.upgrade <= 100000, "Invalid price, upgrade cost, or minimum player level.");
    if (c.id > 0) require(card(c.id).effect == c.effect, "Existing cards keep their effect type.");
    else require(c.effect == Effect::Strike, "New catalogue cards must be ordinary attacks.");
    if (c.effect == Effect::Strike)
        require(c.power >= 10 && c.power <= 100 && c.length >= 1 && c.length <= 5 && c.damage >= 10 && c.damage <= 50,
                "Attack cards require power 10–100, duration 1–5, and damage 10–50.");
    if (c.effect == Effect::Shield)
        require(c.length >= 1 && c.length <= 5, "Shields require duration 1–5.");
    if (c.effect == Effect::Heal)
        require(c.length >= 1 && c.length <= 5 && c.damage >= 10 && c.damage <= 50, "Healing requires duration 1–5 and heal 10–50.");
    if (!occupiesLane(c.effect)) { c.power = 0; c.damage = 0; c.length = 1; }
    for (const auto &existing : catalog())
        require(existing.id == c.id || existing.name.compare(c.name, Qt::CaseInsensitive) != 0, "Card names must be unique.");
    auto state = root_;
    if (c.id == 0) {
        c.id = number(state, "nextCard", 200);
        state["nextCard"] = c.id + 1;
    }
    auto cards = state.value("cards").toObject();
    cards[key(c.id)] = packCard(c);
    state["cards"] = cards;
    commit(state);
}

void Store::removeCard(const QString &admin, int id)
{
    requireAdmin(admin);
    card(id);
    const auto all = catalog();
    const auto remaining = std::count_if(all.begin(), all.end(), [id](const Card &c) {
        return c.id != id && c.effect == Effect::Strike;
    });
    require(remaining >= deckSize, "Keep at least 20 attack cards in the catalogue.");
    auto state = root_;
    auto cards = state.value("cards").toObject();
    auto users = state.value("users").toObject();
    cards.remove(key(id));
    for (const auto &p : players()) {
        auto data = users.value(p.id).toObject();
        auto owned = p.owned;
        if (!owned.contains(key(id))) continue;
        QJsonArray deck = p.deck;
        owned.remove(key(id));
        if (deck.contains(id)) {
            const auto replace = [&](bool ownedOnly) {
                for (const auto &c : all) {
                    if (c.id == id || c.effect != Effect::Strike || deck.contains(c.id)) continue;
                    if (!ownedOnly || owned.contains(key(c.id))) return c.id;
                }
                return 0;
            };
            const int spare = replace(true);
            const int substitute = spare ? spare : replace(false);
            require(substitute != 0, "No replacement card is available.");
            for (int i = 0; i < deck.size(); ++i)
                if (deck.at(i).toInt() == id) { deck[i] = substitute; break; }
            if (!spare) owned[key(substitute)] = 1;
        }
        data["owned"] = owned;
        data["deck"] = deck;
        users[p.id] = data;
    }
    state["users"] = users;
    state["cards"] = cards;
    commit(state);
}

int Store::ownedLevel(const QString &id, int cardId) const { return number(player(id).owned, key(cardId)); }

void Store::buy(const QString &id, int cardId)
{
    const auto c = card(cardId);
    auto data = account(id);
    auto cards = data.value("owned").toObject();
    require(!cards.contains(key(cardId)), "You already own this card.");
    require(number(data, "coins") >= c.price, "You do not have enough coins.");
    changeBalance(data, -c.price);
    cards[key(cardId)] = 1;
    data["owned"] = cards;
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
}

void Store::upgrade(const QString &id, int cardId)
{
    const auto c = card(cardId);
    auto data = account(id);
    auto cards = data.value("owned").toObject();
    const int level = number(cards, key(cardId));
    require(level > 0, "Purchase the card before upgrading it.");
    require(c.effect == Effect::Strike || c.effect == Effect::Heal, "This spell has a fixed effect.");
    require(level < maxCardLevel, "This card has reached its maximum level.");
    require(number(data, "level") >= requiredLevel(c, level), "Reach the required player level first.");
    const int cost = upgradePrice(c, level);
    require(number(data, "coins") >= cost, "You do not have enough coins.");
    changeBalance(data, -cost);
    cards[key(cardId)] = level + 1;
    data["owned"] = cards;
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
}

void Store::setDeck(const QString &id, const std::vector<int> &ids)
{
    require(ids.size() == deckSize, "Select exactly 20 cards.");
    auto data = account(id);
    const auto owned = data.value("owned").toObject();
    QJsonArray deck;
    int attacks = 0;
    for (int cardId : ids) {
        require(owned.contains(key(cardId)) && !deck.contains(cardId), "Deck cards must be unique and unlocked.");
        if (card(cardId).effect == Effect::Strike) ++attacks;
        deck.append(cardId);
    }
    require(attacks >= 11, "A deck needs at least 11 attack cards.");
    data["deck"] = deck;
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
}

Fighter Store::fighter(const QString &id, int faction, bool phaseOne) const
{
    const auto p = player(id);
    require(!p.admin && faction >= 0 && faction < int(factions.size()), "Invalid player or character.");
    Fighter fighter{p.nickname, faction, maxHp(p.level), {}, false};
    for (const auto &value : p.deck) {
        const auto c = card(value.toInt());
        if (phaseOne || !isPhaseOneSpell(c.effect)) fighter.deck.push_back(withLevel(c, number(p.owned, key(c.id), 1)));
    }
    // A terminal deck can contain three console-only spells.
    if (!phaseOne && fighter.deck.size() < deckSize) {
        for (const auto &c : catalog()) {
            if (!p.owned.contains(key(c.id)) || isPhaseOneSpell(c.effect) || p.deck.contains(c.id)) continue;
            fighter.deck.push_back(withLevel(c, number(p.owned, key(c.id), 1)));
            if (fighter.deck.size() == deckSize) break;
        }
    }
    require(!fighter.deck.empty(), "Set a usable deck before playing.");
    return fighter;
}

Fighter Store::computer(int stage)
{
    require(stage >= 1 && stage <= 5, "Choose a campaign stage from 1 to 5.");
    const int faction = (stage - 1) % int(factions.size());
    Fighter result{stages[stage - 1], faction, 75 + stage * 10, {}, true};
    for (const auto &card : initialCards())
        if ((card.effect == Effect::Strike && (card.faction == faction || card.length <= 3)) ||
            (card.effect != Effect::Strike && !isPhaseOneSpell(card.effect) && card.effect != Effect::Shorten))
            result.deck.push_back(withLevel(card, 1 + (stage - 1) / 2));
    return result;
}

void Store::startCampaign(const QString &id, int faction)
{
    require(faction >= 0 && faction < int(factions.size()), "Select a character.");
    auto data = account(id);
    data["stage"] = 1;
    data["faction"] = faction;
    auto state = root_;
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    commit(state);
}

std::vector<HistoryEntry> Store::history(const QString &id, int sort, bool descending) const
{
    std::vector<HistoryEntry> result;
    const auto rows = account(id).value("history").toArray();
    for (const auto &value : rows) {
        const auto row = value.toObject();
        result.push_back({row.value("date").toString(), row.value("result").toString(),
                          row.value("opponent").toString(), row.value("mode").toString(),
                          number(row, "opponentLevel"), number(row, "xp"), number(row, "coins")});
    }
    const auto less = [sort](const HistoryEntry &a, const HistoryEntry &b) {
        switch (sort) {
        case 1: return std::tie(a.result, a.date) < std::tie(b.result, b.date);
        case 2: return std::make_tuple(a.opponent.toCaseFolded(), a.date) < std::make_tuple(b.opponent.toCaseFolded(), b.date);
        case 3: return std::tie(a.opponentLevel, a.date) < std::tie(b.opponentLevel, b.date);
        default: return a.date < b.date;
        }
    };
    std::stable_sort(result.begin(), result.end(), [&](const auto &a, const auto &b) {
        return descending ? less(b, a) : less(a, b);
    });
    return result;
}

QString Store::reserveWager(const QString &first, const QString &second, int amount)
{
    require(first != second && amount > 0 && amount <= 500000000, "Enter a positive equal stake for two different players.");
    auto a = account(first);
    auto b = account(second);
    require(!a.value("admin").toBool() && !b.value("admin").toBool(), "Both participants must be players.");
    require(number(a, "coins") >= amount && number(b, "coins") >= amount, "Both players need enough coins.");
    const auto ticket = uuid();
    changeBalance(a, -amount);
    changeBalance(b, -amount);
    auto state = root_;
    auto users = state.value("users").toObject();
    auto wagers = state.value("wagers").toObject();
    users[first] = a;
    users[second] = b;
    wagers[ticket] = QJsonObject{{"first", first}, {"second", second}, {"amount", amount}};
    state["users"] = users;
    state["wagers"] = wagers;
    commit(state);
    return ticket;
}

void Store::refundWager(const QString &ticket)
{
    auto state = root_;
    auto wagers = state.value("wagers").toObject();
    if (!wagers.contains(ticket)) return;
    auto users = state.value("users").toObject();
    const auto entry = wagers.take(ticket).toObject();
    for (const auto &field : {"first", "second"}) {
        const auto id = entry.value(field).toString();
        auto data = users.value(id).toObject();
        changeBalance(data, number(entry, "amount"));
        users[id] = data;
    }
    state["users"] = users;
    state["wagers"] = wagers;
    commit(state);
}

MatchReceipt Store::settle(const Match &match, const QString &first, const QString &second,
                           const QString &mode, const QString &ticket, int stage, ClanFixture fixture)
{
    require(match.phase() == Phase::Finished && first != second, "The match is not ready to settle.");
    auto state = root_;
    auto users = state.value("users").toObject();
    auto wagers = state.value("wagers").toObject();
    const auto entry = wagers.take(ticket).toObject();
    if (!ticket.isEmpty())
        require(entry.value("first").toString() == first && entry.value("second").toString() == second,
                "This match stake is missing or already settled.");
    const int stake = number(entry, "amount");
    const int winner = match.winner();
    const int firstLevel = player(first).level;
    const int secondLevel = second.isEmpty() ? stage : player(second).level;
    const QString date = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    MatchReceipt receipt;
    for (int i = 0; i < (second.isEmpty() ? 1 : 2); ++i) {
        const QString &id = i == 0 ? first : second;
        auto data = users.value(id).toObject();
        auto &reward = receipt.reward[i];
        const auto &side = match.side(i);
        const bool won = i == winner;
        reward.xp = (won ? 45 + side.dealt / 3 + match.side(1 - i).dealt / 10 :
                     winner == -1 ? 25 : 12) + side.bonusXp;
        reward.coins = (won ? 35 + side.dealt / 4 : winner == -1 ? 12 : 0) + side.bonusCoins;
        if (stage == 5 && won) { reward.coins += 200; reward.xp += 100; }
        awardXp(data, reward);
        if (won) {
            auto owned = data.value("owned").toObject();
            for (const int cardId : side.played) {
                const auto k = key(cardId);
                const int level = number(owned, k);
                if (level == 0 || level >= maxCardLevel) continue;
                const auto c = card(cardId);
                if (c.effect != Effect::Strike && c.effect != Effect::Heal) continue;
                owned[k] = level + 1;
                ++reward.upgraded;
                break;
            }
            data["owned"] = owned;
        }
        changeBalance(data, reward.coins + (won ? 2 * stake : winner == -1 ? stake : 0));
        reward.coins += won ? stake : winner == -1 ? 0 : -stake;
        if (stage > 0) {
            require(number(data, "stage") == stage, "The campaign checkpoint has changed.");
            data["stage"] = won ? stage + 1 : 1;
        }
        auto history = data.value("history").toArray();
        history.append(QJsonObject{{"date", date}, {"result", won ? "Victory" : winner == -1 ? "Draw" : "Defeat"},
            {"opponent", match.side(1 - i).fighter.name}, {"opponentLevel", i == 0 ? secondLevel : firstLevel},
            {"mode", mode}, {"xp", reward.xp}, {"coins", reward.coins}});
        data["history"] = history;
        users[id] = data;
    }
    state["users"] = users;
    state["wagers"] = wagers;
    if (!fixture.war.isEmpty()) receipt.clanStatus = settleClan(state, fixture, first, second, winner);
    commit(state);
    return receipt;
}

QJsonArray Store::clans() const
{
    QJsonArray result;
    const auto clans = root_.value("clans").toObject();
    for (const auto &value : clans) result.append(value);
    return result;
}

QJsonObject Store::membership(const QString &id) const { return memberClan(root_.value("clans").toObject(), id); }

QString Store::createClan(const QString &id, const QString &name)
{
    require(membership(id).isEmpty(), "You already belong to a clan.");
    const QString clean = name.trimmed();
    require(!clean.isEmpty() && clean.size() <= 36, "Clan names need 1–36 characters.");
    auto state = root_;
    auto clans = state.value("clans").toObject();
    for (const auto &value : clans)
        require(value.toObject().value("name").toString().compare(clean, Qt::CaseInsensitive) != 0, "Clan names must be unique.");
    auto data = account(id);
    require(number(data, "coins") >= 100, "Creating a clan costs 100 coins.");
    changeBalance(data, -100);
    QString code;
    do { code = QString::number(100000 + randomInt(900000)); } while (clans.contains(code));
    clans[code] = QJsonObject{{"code", code}, {"name", clean}, {"leader", id}, {"members", QJsonArray{id}},
                              {"wins", 0}, {"losses", 0}, {"points", 0}};
    auto users = state.value("users").toObject();
    users[id] = data;
    state["users"] = users;
    state["clans"] = clans;
    commit(state);
    return code;
}

void Store::joinClan(const QString &id, const QString &code)
{
    require(membership(id).isEmpty(), "You already belong to a clan.");
    auto state = root_;
    auto clans = state.value("clans").toObject();
    auto clan = clans.value(code).toObject();
    require(!clan.isEmpty(), "Clan code does not exist.");
    auto members = clan.value("members").toArray();
    members.append(id);
    clan["members"] = members;
    clans[code] = clan;
    state["clans"] = clans;
    commit(state);
}

void Store::startWar(const QString &id, const QString &opponentCode)
{
    auto state = root_;
    const auto clans = state.value("clans").toObject();
    auto wars = state.value("wars").toObject();
    const auto ours = memberClan(clans, id);
    const auto theirs = clans.value(opponentCode).toObject();
    const auto ourCode = ours.value("code").toString();
    require(ours.value("leader").toString() == id, "Only a clan leader can start a war.");
    require(!theirs.isEmpty() && ourCode != opponentCode, "Choose a different clan code.");
    for (const auto &value : wars) {
        const auto war = value.toObject();
        require(war.value("finished").toBool() || (!includesClan(war, ourCode) && !includesClan(war, opponentCode)),
                "One of these clans already has an active war.");
    }
    std::array<std::vector<QString>, 2> members;
    for (const auto &v : ours.value("members").toArray()) members[0].push_back(v.toString());
    for (const auto &v : theirs.value("members").toArray()) members[1].push_back(v.toString());
    for (auto &side : members) std::shuffle(side.begin(), side.end(), *QRandomGenerator::system());
    QJsonArray pairs;
    for (size_t i = 0; i < std::min(members[0].size(), members[1].size()); ++i)
        pairs.append(QJsonObject{{"a", members[0][i]}, {"b", members[1][i]}, {"result", -2}});
    wars[uuid()] = QJsonObject{{"left", ourCode}, {"right", opponentCode}, {"pairs", pairs}, {"finished", false}};
    state["wars"] = wars;
    commit(state);
}

ClanFixture Store::clanFixture(const QString &id) const
{
    const auto wars = root_.value("wars").toObject();
    for (auto it = wars.begin(); it != wars.end(); ++it) {
        const auto war = it.value().toObject();
        if (war.value("finished").toBool()) continue;
        const auto pairs = war.value("pairs").toArray();
        for (int i = 0; i < pairs.size(); ++i) {
            const auto pair = pairs.at(i).toObject();
            if (number(pair, "result") != -2) continue;
            const auto a = pair.value("a").toString();
            const auto b = pair.value("b").toString();
            if (a == id || b == id) return {it.key(), a == id ? b : a, i};
        }
    }
    return {};
}

QString Store::settleClan(QJsonObject &state, const ClanFixture &fixture,
                          const QString &first, const QString &second, int winner)
{
    auto wars = state.value("wars").toObject();
    auto war = wars.value(fixture.war).toObject();
    auto pairs = war.value("pairs").toArray();
    require(!war.value("finished").toBool() && fixture.pair >= 0 && fixture.pair < pairs.size(),
            "This clan fixture has already ended.");
    auto pair = pairs.at(fixture.pair).toObject();
    const auto a = pair.value("a").toString();
    const auto b = pair.value("b").toString();
    require(number(pair, "result") == -2 && ((a == first && b == second) || (a == second && b == first)),
            "This result does not match the scheduled clan fixture.");
    pair["result"] = winner < 0 ? -1 : a == first ? winner : 1 - winner;
    pairs[fixture.pair] = pair;
    war["pairs"] = pairs;
    wars[fixture.war] = war;
    state["wars"] = wars;
    int wins[2]{};
    for (const auto &value : pairs) {
        const int result = number(value.toObject(), "result");
        if (result == -2) return "Clan fixture recorded. Other fixtures remain.";
        if (result >= 0) ++wins[result];
    }

    auto clans = state.value("clans").toObject();
    const auto left = war.value("left").toString();
    const auto right = war.value("right").toString();
    const auto leftClan = clans.value(left).toObject();
    const auto rightClan = clans.value(right).toObject();
    if (wins[0] == wins[1] && !war.value("tieBreak").toBool()) {
        pairs.append(QJsonObject{{"a", leftClan.value("leader")}, {"b", rightClan.value("leader")}, {"result", -2}});
        war["pairs"] = pairs;
        war["tieBreak"] = true;
        wars[fixture.war] = war;
        state["wars"] = wars;
        return "Clan scores are tied. A leader tiebreak is scheduled.";
    }
    war["finished"] = true;
    wars[fixture.war] = war;
    state["wars"] = wars;
    if (wins[0] == wins[1]) return "The clan war ended in a draw.";
    const bool leftWon = wins[0] > wins[1];
    const auto winningCode = leftWon ? left : right;
    const auto losingCode = leftWon ? right : left;
    auto winning = clans.value(winningCode).toObject();
    auto losing = clans.value(losingCode).toObject();
    winning["wins"] = number(winning, "wins") + 1;
    winning["points"] = number(winning, "points") + 3;
    losing["losses"] = number(losing, "losses") + 1;
    clans[winningCode] = winning;
    clans[losingCode] = losing;
    state["clans"] = clans;

    QStringList participants;
    for (const auto &value : pairs) {
        const auto participant = value.toObject().value(leftWon ? "a" : "b").toString();
        if (!participants.contains(participant)) participants.append(participant);
    }
    const int perPlayer = 300 / int(participants.size());
    auto users = state.value("users").toObject();
    for (const auto &participant : participants) {
        auto data = users.value(participant).toObject();
        changeBalance(data, perPlayer);
        users[participant] = data;
    }
    state["users"] = users;
    return QString("%1 wins the clan war. Each participant earned %2 coins.")
        .arg(winning.value("name").toString()).arg(perPlayer);
}
}
