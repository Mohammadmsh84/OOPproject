#include "audio.hpp"

#include <QAudioDevice>
#include <QDataStream>
#include <QFile>
#include <QMediaDevices>
#include <QUrl>
#include <algorithm>
#include <array>
#include <cmath>

namespace relay {
namespace {
constexpr int sampleRate = 22050;
constexpr double tau = 6.283185307179586;

void writeWave(const QString &path, int track)
{
    const bool effect = track < 0;
    const int count = effect ? sampleRate / 5 : sampleRate * 8;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return;
    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + count * 2);
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << quint32(sampleRate)
        << quint32(sampleRate * 2) << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << quint32(count * 2);
    constexpr std::array<std::array<double, 8>, 2> melodies{{
        {{130.81, 155.56, 196.00, 261.63, 130.81, 164.81, 196.00, 155.56}},
        {{146.83, 220.00, 261.63, 349.23, 164.81, 246.94, 293.66, 220.00}}
    }};
    for (int i = 0; i < count; ++i) {
        const double t = double(i) / sampleRate;
        double sample;
        if (effect) {
            sample = 0.35 * std::sin(tau * (460 * t - 840 * t * t)) * std::exp(-21 * t);
        } else {
            const double n = melodies.at(track).at(int(t));
            const double local = t - std::floor(t);
            const double envelope = std::min({1.0, local * 35, (1.0 - local) * 7});
            sample = envelope * (0.18 * std::sin(tau * n * local) +
                                  0.06 * std::sin(tau * n * 2 * local) +
                                  0.07 * std::sin(tau * n * 0.5 * local));
        }
        out << qint16(sample * 32767);
    }
}
}

Audio::Audio()
{
    if (!directory_.isValid() || QMediaDevices::defaultAudioOutput().isNull()) return;
    for (int track = 0; track < 2; ++track) writeWave(directory_.filePath(QString::number(track) + ".wav"), track);
    writeWave(directory_.filePath("hit.wav"), -1);
    music_.setLoopCount(QSoundEffect::Infinite);
    hit_.setSource(QUrl::fromLocalFile(directory_.filePath("hit.wav")));
    QObject::connect(&music_, &QSoundEffect::statusChanged, &music_, [this] {
        if (music_.status() == QSoundEffect::Ready && musicEnabled_ && musicVolume_ > 0) music_.play();
    });
}

void Audio::apply(int track, int musicVolume, int effectsVolume, bool musicEnabled, bool effectsEnabled)
{
    musicVolume_ = musicVolume;
    effectsVolume_ = effectsVolume;
    musicEnabled_ = musicEnabled;
    effectsEnabled_ = effectsEnabled;
    music_.setVolume(musicVolume_ / 100.0);
    hit_.setVolume(effectsVolume_ / 100.0);
    if (hit_.source().isEmpty()) return;
    if (track_ != track) {
        track_ = track;
        music_.stop();
        music_.setSource(QUrl::fromLocalFile(directory_.filePath(QString::number(track_) + ".wav")));
    }
    if (!musicEnabled_ || musicVolume_ == 0) music_.stop();
    else if (music_.isLoaded() && !music_.isPlaying()) music_.play();
}

void Audio::hit()
{
    if (effectsEnabled_ && effectsVolume_ > 0 && hit_.isLoaded()) hit_.play();
}
}
