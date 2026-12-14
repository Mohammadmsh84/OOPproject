#pragma once

#include "cards.hpp"
#include <QSoundEffect>
#include <QTemporaryDir>
#include <map>
#include <memory>

namespace relay {
class Audio {
public:
    Audio();
    void apply(int track, int musicVolume, int effectsVolume, bool musicEnabled, bool effectsEnabled);
    void hit();
    void playCard(const Card &card);
    static QByteArray cardWave(const Card &card);
private:
    QTemporaryDir directory_;
    QSoundEffect music_;
    QSoundEffect hit_;
    std::map<int, std::unique_ptr<QSoundEffect>> sounds_;
    int track_ = -1;
    int musicVolume_ = 0;
    int effectsVolume_ = 0;
    bool musicEnabled_ = false;
    bool effectsEnabled_ = false;
};
}
