#pragma once

#include <QSoundEffect>
#include <QTemporaryDir>

namespace relay {
class Audio {
public:
    Audio();
    void apply(int track, int musicVolume, int effectsVolume, bool musicEnabled, bool effectsEnabled);
    void hit();
private:
    QTemporaryDir directory_;
    QSoundEffect music_;
    QSoundEffect hit_;
    int track_ = -1;
    int musicVolume_ = 0;
    int effectsVolume_ = 0;
    bool musicEnabled_ = false;
    bool effectsEnabled_ = false;
};
}
