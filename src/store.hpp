#pragma once

#include "match.hpp"

#include <QJsonArray>
#include <QJsonObject>
#include <QLockFile>
#include <QStringList>
#include <memory>

namespace relay {
class RuleError : public std::runtime_error {
public:
    explicit RuleError(const QString &message) : std::runtime_error(message.toUtf8().constData()) {}
};

struct Captcha {
    QString question;
    int answer;
    static Captcha generate();
    void verify(const QString &input) const;
};

struct Player {
    QString id, username, nickname, email;
    int question = 0;
    int level = 1, xp = 0, coins = 400;
    int stage = 0, faction = 0;
    bool admin = false;
    QJsonObject owned;
    QJsonArray deck;
};

struct Registration {
    QString username, nickname, email, password, confirmation;
    int question;
    QString answer, answerConfirmation;
};

struct HistoryEntry {
    QString date, result, opponent, mode;
    int opponentLevel, xp, coins;
};

struct Reward {
    int xp = 0, coins = 0, levelUps = 0, upgraded = 0;
};

struct MatchReceipt {
    std::array<Reward, 2> reward{};
    QString clanStatus;
};

struct ClanFixture {
    QString war, opponent;
    int pair = -1;
};

class Store {
public:
    explicit Store(QString file);
    static QString defaultPath();
    static const QStringList &questions();
    static QString randomPassword();
    static void validatePassword(const QString &password);

    bool hasAdmin() const;
    Player registerPlayer(const Registration &form, const Captcha &captcha, const QString &input);
    Player createAdmin(const QString &password);
    Player login(const QString &username, const QString &password);
    int waitSeconds(const QString &username) const;
    QString questionFor(const QString &username) const;
    Player recover(const QString &username, const QString &answer, const QString &password,
                   const QString &confirmation);
    Player player(const QString &id) const;
    std::vector<Player> players() const;
    void editProfile(const QString &id, const QString &username, const QString &nickname, const QString &email);
    void changePassword(const QString &id, const QString &previous, const QString &password,
                        const QString &confirmation, const Captcha &captcha, const QString &input);
    std::vector<Card> catalog() const;
    Card card(int id) const;
    void saveCard(const QString &admin, Card card);
    void removeCard(const QString &admin, int card);
    int ownedLevel(const QString &id, int card) const;
    void buy(const QString &id, int card);
    void upgrade(const QString &id, int card);
    void setDeck(const QString &id, const std::vector<int> &ids);
    Fighter fighter(const QString &id, int faction, bool phaseOne) const;
    static Fighter computer(int stage);
    std::vector<HistoryEntry> history(const QString &id, int sort = 0, bool descending = true) const;
    void startCampaign(const QString &id, int faction);
    QString reserveWager(const QString &first, const QString &second, int amount);
    void refundWager(const QString &ticket);
    MatchReceipt settle(const Match &match, const QString &first, const QString &second,
                        const QString &mode, const QString &ticket = {}, int stage = 0,
                        ClanFixture fixture = {});

    QJsonArray clans() const;
    QJsonObject membership(const QString &id) const;
    QString createClan(const QString &id, const QString &name);
    void joinClan(const QString &id, const QString &code);
    void startWar(const QString &id, const QString &opponentCode);
    ClanFixture clanFixture(const QString &id) const;

private:
    QString file_;
    std::unique_ptr<QLockFile> lock_;
    QJsonObject root_;

    void commit(QJsonObject state);
    QJsonObject account(const QString &id) const;
    QString userId(const QString &username) const;
    void checkIdentity(const QString &username, const QString &nickname, const QString &email,
                       const QString &excluding = {}) const;
    void requireAdmin(const QString &id) const;
    static Player unpack(const QString &id, const QJsonObject &data);
    static QString settleClan(QJsonObject &state, const ClanFixture &fixture,
                              const QString &first, const QString &second, int winner);
};
}
