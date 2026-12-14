#pragma once

#include "art.hpp"
#include "match.hpp"

#include <functional>

class QLabel;
class QHBoxLayout;
class QProgressBar;
class QPushButton;
class QKeyEvent;
class QShortcut;

namespace relay {
class Arena : public CityBackdrop {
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
    QLabel *banner_, *round_, *detail_, *detailTitle_, *detailIcon_, *status_;
    QPushButton *spell_, *pass_, *hit_;
    QProgressBar *meter_;
    QShortcut *strikeKey_;
    int selected_ = -1;
    std::array<QWidget *, 2> players_;
    std::array<QHBoxLayout *, 2> hands_;
    std::array<std::array<QPushButton *, laneSize>, 2> cells_;
    std::vector<QPushButton *> handButtons_;
    void choose(int index);
    void placeAt(int player, int column);
    void playSpell();
    void refreshSelection();
    void showCard(int player, int column);
    void preview(const Card &card, int character);
    void restorePreview();
    void drawHand(int player, bool active);
};
}
