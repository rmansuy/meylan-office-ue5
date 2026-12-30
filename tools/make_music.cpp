// Makes the music of the menu, Import/sounds/music_1.wav: a dark and quiet guitar, that starts again without a gap.
//     clang++ -std=c++20 -O3 tools/make_music.cpp -o Intermediate/make_music && Intermediate/make_music
// then tools/make_assets.sh import
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <numbers>
#include <random>
#include <vector>

namespace {

using Samples = std::vector<float>;

constexpr int kRate = 44100;
constexpr float kTurn = 2 * std::numbers::pi_v<float>;
constexpr float kBeat = 60.0f / 180;
constexpr int kNotes = 64;       // one on each beat
constexpr float kPeak = 0.6f;    // the voices of the game reach 0.97
constexpr int kTune[2][8] = {{0, 7, 12, 15, 14, 12, 7, 3}, {0, 8, 12, 15, 13, 12, 8, 1}};  // semitones, from the low D

// A string is a noise that goes round and loses its high notes (Karplus-Strong).
void pluck(Samples& out, float at, float hertz, std::mt19937& dice) {
    constexpr float kBright = 0.28f, kDull = 0.45f, kSeconds = 2.4f, kDecay = 3.5f;
    const float period = kRate / hertz - 0.5f;
    const int size = static_cast<int>(period);
    const float part = period - static_cast<float>(size);
    std::uniform_real_distribution<float> noise(-1, 1);
    Samples string(static_cast<std::size_t>(size) + 1);
    float soft = 0;
    for (float& s : string) s = soft += kBright * (noise(dice) - soft);
    const float loss = std::pow(0.001f, 1 / (kDecay * hertz));
    const int first = static_cast<int>(at * kRate), count = static_cast<int>(kSeconds * kRate);
    float last = 0;
    for (int i = 0, p = 0; i < count; ++i) {
        const int next = (p + 1) % (size + 1);
        const float s = string[p] * (1 - part) + string[next] * part;
        string[p] = loss * (s * (1 - kDull) + last * kDull);
        last = s;
        p = next;
        out[(first + i) % out.size()] += s * std::min(1.0f, (count - i) / 2000.0f);  // the end goes over the beginning
    }
}

void drum(Samples& out, float at, float loud) {
    float turn = 0;
    for (int i = 0; i < kRate / 2; ++i) {
        const float t = static_cast<float>(i) / kRate;
        turn += kTurn * 52 * (1 + 0.6f * std::exp(-t * 25)) / kRate;
        out[(static_cast<std::size_t>(at * kRate) + i) % out.size()] += loud * std::sin(turn) * std::exp(-t * 9);
    }
}

// Echoes that come back shorter and duller. Twice around: the second time, the end is already in the beginning.
Samples room(const Samples& in, std::initializer_list<float> milliseconds) {
    Samples out(in.size());
    for (float each : milliseconds) {
        const std::size_t late = static_cast<std::size_t>(each * kRate / 1000), n = in.size();
        Samples echo(n);
        float soft = 0;
        for (std::size_t i = 0; i < 2 * n; ++i) {
            soft += 0.45f * (echo[(i + n - late) % n] - soft);
            echo[i % n] = in[i % n] + 0.82f * soft;
        }
        for (std::size_t i = 0; i < n; ++i) out[i] += 0.25f * (echo[i] - in[i]);
    }
    return out;
}

template <typename T>
void put(std::ofstream& file, T value) {
    file.write(reinterpret_cast<const char*>(&value), sizeof value);
}

}  // namespace

int main() {
    std::mt19937 dice(7);
    const std::size_t size = static_cast<std::size_t>(kNotes * kBeat * kRate);
    Samples dry(size);
    for (int i = 0; i < kNotes; ++i) pluck(dry, i * kBeat, 146.83f * std::pow(2.0f, kTune[i / 8 % 2][i % 8] / 12.0f), dice);
    for (int i = 0; i < kNotes; i += 8) {
        drum(dry, i * kBeat, 0.35f);
        drum(dry, (i + 0.5f) * kBeat, 0.22f);
    }
    // A low note under it, that fits in the loop.
    const float round = kTurn / static_cast<float>(size);
    const float low = std::round(36.7f * kNotes * kBeat);
    for (std::size_t i = 0; i < size; ++i) dry[i] += 0.05f * std::sin(low * round * i) * (1 + 0.5f * std::sin(4 * round * i));

    const Samples left = room(dry, {29.7f, 37.1f, 41.3f, 53.9f}), right = room(dry, {31.3f, 35.9f, 43.7f, 51.1f});
    float most = 0;
    for (std::size_t i = 0; i < size; ++i) most = std::max({most, std::abs(dry[i] + left[i]), std::abs(dry[i] + right[i])});

    std::ofstream file("Import/sounds/music_1.wav", std::ios::binary);
    const std::uint32_t bytes = static_cast<std::uint32_t>(size) * 4;
    file << "RIFF";
    put<std::uint32_t>(file, 36 + bytes);
    file << "WAVEfmt ";
    put<std::uint32_t>(file, 16);
    put<std::uint16_t>(file, 1);
    put<std::uint16_t>(file, 2);
    put<std::uint32_t>(file, kRate);
    put<std::uint32_t>(file, kRate * 4);
    put<std::uint16_t>(file, 4);
    put<std::uint16_t>(file, 16);
    file << "data";
    put(file, bytes);
    for (std::size_t i = 0; i < size; ++i)
        for (float s : {dry[i] + left[i], dry[i] + right[i]}) put(file, static_cast<std::int16_t>(s / most * kPeak * 32767));
    std::printf("%.1f seconds\n", static_cast<float>(size) / kRate);
}
