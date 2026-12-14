#pragma once

#include "audio.hpp"
#include "store.hpp"

#include <QMainWindow>
#include <QSettings>
#include <QTimer>
#include <functional>
#include <memory>

class QCloseEvent;
class QLabel;
class QVBoxLayout;

namespace relay {
class Arena;

class Window : public QMainWindow {
public:
    explicit Window(Store &store);
    ~Window() override;
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    Store &store_;
    Audio audio_;
    QSettings settings_;
    QTimer clock_;
    QWidget *page_ = nullptr;
    Arena *arena_ = nullptr;
    QLabel *notice_ = nullptr;
    QString user_, opponent_, mode_, ticket_;
    int stage_ = 0, strikeTick_ = 0;
    std::unique_ptr<Match> match_;

    QVBoxLayout *page(const QString &title, const QString &detail = {},
                      std::function<void()> back = {});
    void applySettings();
    void guarded(const std::function<void()> &action);
    void showWelcome();
    void showLogin();
    void showRegistration();
    void showRecovery(const QString &username);
    void showHome(const QString &message = {});
    void showModes();
    void showCampaign();
    void showShop();
    void showDeck();
    void showHistory();
    void showProfile();
    void showSettings();
    void showAdmin();
    void editCard(int id);
    void localSetup(bool wager);
    void beginMatch(const QString &opponent, int firstFaction, int secondFaction, int amount, int stage);
    void afterMove();
    void placementComplete();
    void tick();
    void settle();
    void leaveMatch();
};
}
