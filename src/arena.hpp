#pragma once

#include "match.hpp"

#include <QColor>
#include <QPixmap>
#include <QWidget>
#include <functional>

class QLabel;
class QHBoxLayout;
class QProgressBar;
class QPushButton;
class QKeyEvent;
class QShortcut;

namespace relay {
QColor factionColor(int faction);
QPixmap cardArt(int motif, int faction, QSize size);
QPixmap stationArt(QSize size);

class Arena : public QWidget {
public:
    Arena(Match &match, std::function<void()> changed, std::function<void()> close, QWidget *parent = nullptr);
    void render(bool handsChanged = true);
    void meter(int value);
    std::function<void(int)> strike;
protected:
    void keyPressEvent(QKeyEvent *event) override;
private:
    Match &match_;
    std::function<void()> changed_;
    QLabel *banner_, *detail_, *status_;
    QPushButton *spell_, *pass_, *hit_;
    QProgressBar *meter_;
    QShortcut *strikeKey_;
    int selected_ = -1;
    std::array<QLabel *, 2> stats_;
    std::array<QProgressBar *, 2> health_;
    std::array<QHBoxLayout *, 2> hands_;
    std::array<std::array<QPushButton *, laneSize>, 2> cells_;
    std::vector<QPushButton *> handButtons_;
    void choose(int index);
    void placeAt(int player, int column);
    void playSpell();
    void refreshSelection();
    void showCard(int player, int column);
};
}
