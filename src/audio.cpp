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

template<class Generator>
QByteArray wave(int count, Generator sample)
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + count * 2);
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << quint32(sampleRate)
        << quint32(sampleRate * 2) << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << quint32(count * 2);
    for (int i = 0; i < count; ++i)
        out << qint16(std::clamp(sample(double(i) / sampleRate), -1.0, 1.0) * 32767);
    return bytes;
}

QByteArray themeWave(int track)
{
    constexpr std::array<std::array<double, 8>, 2> melodies{{
        {{130.81, 155.56, 196.00, 261.63, 130.81, 164.81, 196.00, 155.56}},
        {{146.83, 220.00, 261.63, 349.23, 164.81, 246.94, 293.66, 220.00}}
    }};
    return wave(sampleRate * 8, [&](double t) {
        const double n = melodies.at(track).at(int(t));
        const double local = t - std::floor(t);
        const double envelope = std::min({1.0, local * 35, (1.0 - local) * 7});
        return envelope * (0.18 * std::sin(tau * n * local) +
                           0.06 * std::sin(tau * n * 2 * local) +
                           0.07 * std::sin(tau * n * 0.5 * local));
    });
}

bool saveSound(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.flush();
}

// A motif specifies a root in Hz, two intervals in semitones, a note spacing
// in milliseconds and a signed pitch sweep. Rows follow the catalogue IDs.
struct Motif {
    double root;
    int second, third, spacing, sweep;
};

Motif motifFor(const Card &card)
{
    static constexpr std::array<Motif, 24> attacks{{
        {660, 7, 12, 62, 90}, {138, -7, 0, 98, -60}, {440, 12, 19, 53, 280},
        {165, 7, -5, 85, -70}, {310, 3, 10, 44, 220}, {392, 4, 12, 105, 145},
        {690, 3, -5, 42, -160}, {185, 5, 12, 108, -50}, {330, 7, 3, 80, 195},
        {265, 12, -5, 66, 320}, {210, -5, -12, 122, -70}, {523, 7, 14, 93, -210},
        {135, 12, -2, 71, -70}, {112, 7, 0, 133, -45}, {370, -4, 8, 41, -190},
        {155, 4, 7, 117, 125}, {485, -7, 5, 84, -205}, {200, 1, -3, 54, -85},
        {880, -12, 0, 50, 0}, {590, 6, 12, 49, 245}, {622, 1, -6, 57, -120},
        {245, 7, 15, 123, 80}, {493, -5, -12, 104, 0}, {293, 12, 24, 91, 225}
    }};
    static constexpr std::array<Motif, 10> spells{{
        {220, 7, 19, 76, 80}, {523, 4, 7, 114, 0}, {260, 12, 19, 48, 390},
        {700, -8, 4, 88, -205}, {349, 5, 12, 86, 45}, {932, -7, -19, 72, -140},
        {460, 7, -5, 70, 180}, {433, 1, -11, 55, -130}, {659, 0, 12, 102, 0},
        {196, -2, -7, 110, -44}
    }};
    if (card.id >= 1 && card.id <= int(attacks.size())) return attacks[card.id - 1];
    if (card.id >= 101 && card.id < 101 + int(spells.size())) return spells[card.id - 101];
    // Custom catalogue entries retain a stable sound across restarts and upgrades.
    const auto id = quint32(card.id) * 2654435761u;
    return {160.0 + id % 550, int((id >> 10) % 17) - 5, int((id >> 15) % 21) - 7,
            48 + int((id >> 20) % 75), int((id >> 24) % 180) - 60};
}
}

QByteArray Audio::cardWave(const Card &card)
{
    const auto motif = motifFor(card);
    const double gap = motif.spacing / 1000.0;
    const bool healing = card.effect == Effect::Heal;
    const double tail = healing ? 0.50 : 0.27;
    const std::array<double, 3> tones{motif.root, motif.root * std::exp2(motif.second / 12.0),
                                    motif.root * std::exp2(motif.third / 12.0)};
    return wave(int(sampleRate * (gap * 2 + tail)), [&](double t) {
        double mix = 0;
        for (int note = 0; note < 3; ++note) {
            const double age = t - gap * note;
            if (age <= 0 || age >= tail) continue;
            const double phase = tau * (tones[note] * age + 0.5 * motif.sweep * age * age / tail);
            const double env = std::min(1.0, age * 290) * std::exp(-5.4 * age / tail)
                             * std::min(1.0, (tail - age) * 100);
            double voice = std::sin(phase);
            switch (card.faction) {
            case 0: voice += 0.42 * std::sin(phase * 2.01); break;
            case 1: voice += 0.52 * std::sin(phase * 1.5 + 2 * std::sin(32 * age)); break;
            case 2: voice += 0.48 * std::sin(phase * 3.42) + 0.4 * std::sin(phase * 0.5); break;
            case 3: voice *= 0.8 + 0.5 * std::sin(8 * phase + 1.8 * std::sin(50 * age)); break;
            }
            mix += voice * env * (0.40 - 0.045 * note);
        }
        if (card.effect == Effect::Strike)
            mix += 0.35 * std::sin(tau * (158 * t - 490 * t * t)) * std::exp(-29 * t);
        return mix;
    });
}

Audio::Audio()
{
    if (!directory_.isValid() || QMediaDevices::defaultAudioOutput().isNull()) return;
    for (int track = 0; track < 2; ++track)
        saveSound(directory_.filePath(QString::number(track) + ".wav"), themeWave(track));
    const auto impact = wave(sampleRate / 5, [](double t) {
        return 0.35 * std::sin(tau * (460 * t - 840 * t * t)) * std::exp(-21 * t);
    });
    saveSound(directory_.filePath("hit.wav"), impact);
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
    const auto volume = effectsEnabled_ ? effectsVolume_ / 100.0 : 0.0;
    hit_.setVolume(volume);
    for (const auto &sound : sounds_) sound.second->setVolume(volume);
    if (hit_.source().isEmpty()) return;
    if (track_ != track) {
        track_ = track;
        music_.stop();
        music_.setSource(QUrl::fromLocalFile(directory_.filePath(QString::number(track_) + ".wav")));
    }
    if (!musicEnabled_ || musicVolume_ == 0) music_.stop();
    else if (music_.isLoaded() && !music_.isPlaying()) music_.play();
}

void Audio::playCard(const Card &card)
{
    if (!effectsEnabled_ || effectsVolume_ == 0 || hit_.source().isEmpty()) return;
    const int key = card.id * 4 + card.faction;
    auto sound = sounds_.find(key);
    if (sound == sounds_.end()) {
        const auto path = directory_.filePath(QString("card-%1.wav").arg(key));
        if (!saveSound(path, cardWave(card))) return;
        auto effect = std::make_unique<QSoundEffect>();
        effect->setVolume(effectsVolume_ / 100.0);
        effect->setSource(QUrl::fromLocalFile(path));
        sound = sounds_.emplace(key, std::move(effect)).first;
    }
    sound->second->play();
}

void Audio::hit()
{
    if (effectsEnabled_ && effectsVolume_ > 0 && hit_.isLoaded()) hit_.play();
}
}
