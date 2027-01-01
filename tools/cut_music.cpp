// Cuts the music of the game out of recorded songs: each piece starts again without being noticed.
//     clang++ -std=c++20 -O3 tools/cut_music.cpp -o Intermediate/cut_music && Intermediate/cut_music <folder> [name]
// then tools/make_assets.sh import
// The folder has the songs of Import/music/LICENSE.txt, as recon.wav, fight.wav, hellfire.wav and serenade.wav: 44100 Hz, 16 bits, stereo. Needs macOS.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

constexpr int kRate = 44100;
constexpr int kFade = kRate / 25;  // over the place where it starts again

struct Sound {
    std::vector<float> left, right;
    std::size_t size() const { return left.size(); }
};

struct Opening {  // the beginning of a song, that fades at the end
    const char* song;
    const char* name;
    int seconds, fade;
    float level;  // decibels, on average
};

struct Piece {
    const char* song;
    const char* name;
    double beats_a_minute;
    int from, to;          // bars: where it may begin
    int shortest, longest;  // bars
    float level;            // decibels, on average
};

constexpr Piece kPieces[] = {
    {"recon", "fight_1", 150, 0, 16, 32, 44, -16},
    {"fight", "fight_2", 90, 0, 8, 18, 28, -16},
    {"hellfire", "boss_1", 140, 1, 24, 32, 44, -15},
    {"recon", "menu_1", 150, 0, 12, 20, 32, -24},
};

constexpr Opening kEnding{"serenade", "ending_1", 66, 5, -19};

Sound load(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), {});
    const auto number = [&](std::size_t at) { std::uint32_t n = 0; std::memcpy(&n, &bytes[at], 4); return n; };
    std::size_t at = 12;
    while (at + 8 < bytes.size() && std::memcmp(&bytes[at], "data", 4) != 0) at += 8 + number(at + 4);
    if (at + 8 >= bytes.size()) std::fprintf(stderr, "%s is not a sound\n", path.c_str()), std::exit(1);
    const std::size_t count = std::min<std::size_t>(number(at + 4), bytes.size() - at - 8) / 4;
    Sound sound{std::vector<float>(count), std::vector<float>(count)};
    for (std::size_t i = 0; i < count; ++i) {
        std::int16_t two[2];
        std::memcpy(two, &bytes[at + 8 + 4 * i], 4);
        sound.left[i] = two[0] / 32768.0f;
        sound.right[i] = two[1] / 32768.0f;
    }
    return sound;
}

// How loud each of some bands of notes is, every 20th of a second.
std::vector<std::vector<float>> bands(const Sound& sound) {
    constexpr float kNotes[] = {60, 120, 240, 480, 960, 1900, 3800, 7600};
    constexpr int kStep = kRate / 20;
    std::vector<std::vector<float>> out;
    for (float hertz : kNotes) {
        const float turn = 6.2831853f * hertz / kRate, width = std::sin(turn) / 2.8f;
        const float a0 = 1 + width, b = width / a0, a1 = -2 * std::cos(turn) / a0, a2 = (1 - width) / a0;
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0, sum = 0;
        std::vector<float> levels;
        for (std::size_t i = 0; i < sound.size(); ++i) {
            const float x = sound.left[i] + sound.right[i], y = b * (x - x2) - a1 * y1 - a2 * y2;
            x2 = x1, x1 = x, y2 = y1, y1 = y;
            sum += y * y;
            if (i % kStep == kStep - 1) levels.push_back(std::log10(sum / kStep + 1e-7f)), sum = 0;
        }
        out.push_back(std::move(levels));
    }
    return out;
}

// How different the music is at two moments, over two bars before and two bars after.
double difference(const std::vector<std::vector<float>>& bands, double one, double other, double bar) {
    double sum = 0;
    int count = 0;
    for (double t = -2 * bar; t < 2 * bar; t += 0.05) {
        const int a = static_cast<int>(std::lround((one + t) * 20)), b = static_cast<int>(std::lround((other + t) * 20));
        if (a < 0 || b >= static_cast<int>(bands[0].size())) continue;
        for (const auto& band : bands) sum += std::abs(band[a] - band[b]), ++count;
    }
    return sum / std::max(1, count);
}

void save(const std::string& path, const Sound& sound) {
    std::ofstream file(path, std::ios::binary);
    const auto put = [&](auto value) { file.write(reinterpret_cast<const char*>(&value), sizeof value); };
    const auto bytes = static_cast<std::uint32_t>(sound.size() * 4);
    file << "RIFF";
    put(36 + bytes);
    file << "WAVEfmt ";
    put(std::uint32_t{16}), put(std::uint16_t{1}), put(std::uint16_t{2});
    put(std::uint32_t{kRate}), put(std::uint32_t{kRate * 4}), put(std::uint16_t{4}), put(std::uint16_t{16});
    file << "data";
    put(bytes);
    for (std::size_t i = 0; i < sound.size(); ++i)
        for (float s : {sound.left[i], sound.right[i]}) put(static_cast<std::int16_t>(std::clamp(s, -1.0f, 1.0f) * 32767));
}

void finish(const std::string& piece, Sound& sound, double power, float level) {
    const float gain = std::pow(10.0f, level / 20) / static_cast<float>(std::sqrt(power / static_cast<double>(sound.size())));
    for (std::vector<float>* side : {&sound.left, &sound.right})
        for (float& s : *side) s *= gain;
    const std::string name = "Import/music/" + piece;
    save(name + ".wav", sound);
    if (std::system(("afconvert -f flac -d flac " + name + ".wav " + name + ".flac").c_str()) != 0) std::exit(1);  // smaller, with nothing lost
    std::remove((name + ".wav").c_str());
}

}  // namespace

int main(int count, char** words) {
    if (count < 2 || count > 3) return std::fprintf(stderr, "cut_music <folder of the songs> [name]\n"), 1;
    const auto wanted = [&](const char* name) { return count == 2 || std::strcmp(words[2], name) == 0; };
    if (wanted(kEnding.name)) {
        Sound song = load(std::string(words[1]) + "/" + kEnding.song + ".wav");
        for (std::vector<float>* side : {&song.left, &song.right}) {
            side->resize(std::min<std::size_t>(side->size(), kEnding.seconds * kRate));
            const int last = kEnding.fade * kRate;
            for (int i = 0; i < last; ++i) (*side)[side->size() - last + i] *= 1 - static_cast<float>(i) / last;
        }
        double power = 0;
        for (std::size_t i = 0; i < song.size(); ++i) power += (song.left[i] * song.left[i] + song.right[i] * song.right[i]) / 2;
        finish(kEnding.name, song, power, kEnding.level);
    }
    for (const Piece& piece : kPieces) {
        if (!wanted(piece.name)) continue;
        const Sound song = load(std::string(words[1]) + "/" + piece.song + ".wav");
        const auto heard = bands(song);
        const double bar = 4 * 60 / piece.beats_a_minute, whole = static_cast<double>(song.size()) / kRate;
        double least = 1e9;
        int first = piece.from, length = piece.shortest;
        for (int from = piece.from; from <= piece.to; ++from)
            for (int bars = piece.shortest; bars <= piece.longest; ++bars) {
                if ((from + bars + 2) * bar > whole) continue;
                const double other = difference(heard, from * bar, (from + bars) * bar, bar) + (bars % 4 ? 0.02 : 0);
                if (other < least) least = other, first = from, length = bars;
            }
        // What follows the end goes over the beginning.
        const auto start = static_cast<std::size_t>(std::llround(first * bar * kRate)), size = static_cast<std::size_t>(std::llround(length * bar * kRate));
        Sound out;
        double power = 0;
        for (std::size_t i = 0; i < size; ++i) {
            const float in = std::min(1.0f, static_cast<float>(i) / kFade);
            const auto mixed = [&](const std::vector<float>& from) {
                return from[start + i] * std::sqrt(in) + (in < 1 ? from[start + size + i] * std::sqrt(1 - in) : 0.0f);
            };
            out.left.push_back(mixed(song.left));
            out.right.push_back(mixed(song.right));
            power += (out.left[i] * out.left[i] + out.right[i] * out.right[i]) / 2;
        }
        finish(piece.name, out, power, piece.level);
        std::printf("%s: %s from %.1f s, %.1f s long, %.3f apart\n", piece.name, piece.song, first * bar, length * bar, least);
    }
}
