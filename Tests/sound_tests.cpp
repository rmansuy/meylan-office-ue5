// Sounds and voices.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>

#include "game/acoustics.h"
#include "game/game.h"
#include "game/music_director.h"
#include "game/sound_director.h"
#include "game/voice_lines.h"
#include "support.h"
#include "tests.h"

namespace {

// The files that become /Game/Sounds: at least one for each name, numbered from 1.
bool has_sound(const std::string& name) { return std::filesystem::exists("Import/sounds/" + name + "_1.wav"); }

// Everything the game asks for has a sound, and Lolo only starts a line when the last one is over or cut on purpose.
void sounds_follow_the_story() {
    std::map<std::string, int> heard;
    bool released = false;
    const auto play = [&](Game& game, SoundDirector& director, float seconds, bool shoot) {
        float talking = 0;
        for (float t = 0; t < seconds; t += 1.0f / 30) {
            Controls controls;
            // Clicks or holds, reloads when it is empty, and changes the weapon every 4 seconds.
            controls.shoot = shoot && (game.arsenal().spec().automatic || (released = !released));
            controls.reload = game.arsenal().rounds() == 0 && game.arsenal().clicks() > 2;
            if (shoot) controls.take = static_cast<WeaponKind>(static_cast<int>(t / 4) % 3);
            controls.advance = 1;
            game.update(controls, 1.0f / 30);
            talking -= 1.0f / 30;
            const auto cues = director.listen(game, 1.0f / 30, talking > 0);
            const bool voice = talking > 0 || std::any_of(cues.begin(), cues.end(), [](const SoundCue& cue) { return cue.voice(); });
            for (const SoundCue& cue : cues) {
                CHECK(cue.voice() || !voice || cue.volume <= 0.15f || cue.name.starts_with("scream"));  // the noises leave room for the voices
                if (cue.place && Arsenal::spec(WeaponKind::Pistol).sound == cue.name) ++heard["enemy"];
                else ++heard[cue.name];
                CHECK(has_sound(cue.name));
                CHECK(cue.volume > 0 && cue.volume <= 1);
                CHECK(cue.lolo == cue.name.starts_with("lolo_") && (!cue.lolo || cue.place));
                CHECK(cue.hero == cue.name.starts_with("hero_"));
                CHECK(cue.boss == cue.name.starts_with("boss_") && (!cue.boss || cue.place));
                if (!cue.voice()) continue;
                CHECK(talking <= 0 || (cue.name != "lolo_help" && cue.name != "lolo_brave"));
                talking = 3;
            }
        }
    };
    Game game(meylan());
    SoundDirector director;
    CHECK(director.listen(game, 0, false).empty());
    play(game, director, 25, true);
    CHECK(heard["hero_jump"] == 1);  // out of the helicopter, once
    CHECK(heard["shot"] + heard["shotgun"] + heard["machine_gun"] == game.shots() && game.shots() > 60);
    for (const char* name : {"shot", "shotgun", "machine_gun", "pump", "case", "reload_pistol", "empty", "take", "barrels_start", "barrels_stop"}) CHECK(heard[name] > 0);
    CHECK(has_sound("reload_machine_gun"));
    CHECK(heard["wall"] > 0 && heard["lolo_help"] > 0 && heard["alarm"] == 1 && heard["step"] > 0);
    for (const char* name : {"rotor", "engine", "parachute", "landing", "truck_doors"}) CHECK(heard[name] > 0);
    play(game, director, 150, false);
    CHECK(game.lost() && heard["danger"] == 1 && heard["lolo_kidnapped"] > 1 && heard["lolo_brave"] > 0);
    CHECK(heard["axe_hit"] > 0 && heard["lolo_axe"] == 1 && has_sound("punch") && has_sound("lolo_punch") && has_sound("lolo_chop"));
    CHECK(heard["lost"] == 1 && heard["lolo_lost"] == 1 && heard["won"] == 0);

    // A new game starts again, without the sounds of the end of the last one.
    Controls again;
    again.restart = true;
    game.update(again, 1.0f / 30);
    CHECK(director.listen(game, 1.0f / 30, false).empty());
    heard.clear();
    play(game, director, 3.5f, false);
    CHECK(heard["hero_jump"] == 1 && heard["lolo_help"] == 0);  // Lolo waits for the player to finish
    play(game, director, 6, false);
    CHECK(heard["lolo_help"] == 1 && heard["lost"] == 0 && heard["lolo_lost"] == 0);
    for (const char* name : {"glass", "metal", "hit", "down", "won", "lolo_freed", "lolo_relieved", "lolo_won", "aim", "wound", "axe", "hero_axe", "gore", "scream_hurt", "scream_death", "scream_player", "water", "splash", "hero_flood"})
        CHECK(has_sound(name));
}

// They say who they are when they get out, then take turns with Lolo.
void boss_talks() {
    Game game(meylan(), 2);
    SoundDirector director;
    std::map<std::string, int> heard;
    float talking = 0, seconds = 0;
    for (; seconds < 400 && game.mission()->state() == Mission::State::Playing && heard["boss_taunt"] < 2; seconds += 1.0f / 30) {
        game.update({}, 1.0f / 30);
        for (const Hacker& hacker : game.mission()->hackers())  // all but the boss are down at once
            if (hacker.kind != HackerKind::Boss && hacker.alive())
                const_cast<Mission*>(game.mission())->shoot(hacker.body.feet() + Vec3{0, 1, 1}, {0, 0, -1}, 2, {999, 999});
        talking -= 1.0f / 30;
        for (const SoundCue& cue : director.listen(game, 1.0f / 30, talking > 0)) {
            if (cue.boss) {
                CHECK(talking <= 0 && game.mission()->boss() && has_sound(cue.name));
                CHECK(cue.name == "boss_here" || heard["boss_here"] == 1);
            }
            ++heard[cue.name];
            if (cue.voice()) talking = 2;
        }
    }
    CHECK(heard["boss_here"] == 1 && heard["boss_taunt"] == 2);
}

// Each recording has its words, to show them on the screen.
void voices_have_words() {
    const VoiceLines words = VoiceLines::load("Content/Data/voices.txt");
    CHECK(words.all().size() == 15);
    for (const auto& [sound, lines] : words.all()) {
        CHECK(sound.starts_with("lolo_") || sound.starts_with("hero_") || sound.starts_with("boss_"));
        const auto recorded = [&](std::size_t n) { return std::filesystem::exists("Import/sounds/" + sound + "_" + std::to_string(n) + ".wav"); };
        for (std::size_t n = 1; n <= lines.size(); ++n) CHECK(recorded(n) && words.text(sound, n) == lines[n - 1]);
        CHECK(!recorded(lines.size() + 1));
        CHECK(words.text(sound, 0).empty() && words.text(sound, lines.size() + 1).empty());
    }
    CHECK(words.text("shot", 1).empty());
}

// Walls and floors stop the sounds, low furniture does not, and each place has its own echo.
void walls_change_the_sounds() {
    const Box floor{{-20, -0.3f, -20}, {20, 0, 20}, {}}, wall{{-0.1f, 0, -20}, {0.1f, 3, 20}, {}};
    const Box desk{{2, 0, -2}, {3, 0.8f, 2}, {}}, roof{{-20, 3, -20}, {20, 3.3f, 20}, {}};
    const std::vector<Box> walls{floor, wall, desk, roof};
    const Vec3 here{5, 1.6f, 0};
    CHECK(Acoustics::muffled(walls, here, here) == 0);
    CHECK(Acoustics::muffled(walls, {1, 0.2f, 0}, here) == 0);  // over the desk
    const float next_room = Acoustics::muffled(walls, {-5, 1.6f, 0}, here);
    CHECK(next_room > 0.3f && next_room < 1);
    CHECK(Acoustics::muffled(walls, {-5, 4, 0}, here) == 1);  // two of them, and never more
    CHECK(Acoustics::muffled(walls, {5, 5, 1}, here) == next_room);
    CHECK(Acoustics::muffled({wall, wall}, {-5, 1.6f, 0}, here) == next_room);  // the same wall

    Box window{{-0.1f, 1, -1}, {0, 2, 1}, {}};
    window.glass = true;
    CHECK(Acoustics::muffled({window}, {-5, 1.6f, 0}, here) == next_room);

    CHECK(Acoustics::around({floor}, here) == Acoustics::Place::Outside);
    CHECK(Acoustics::around({floor, roof}, here) == Acoustics::Place::Hall);
    const Box sides[] = {{{2, 0, -3}, {2.1f, 3, 3}, {}}, {{8, 0, -3}, {8.1f, 3, 3}, {}}, {{2, 0, -3}, {8, 3, -2.9f}, {}}, {{2, 0, 2.9f}, {8, 3, 3}, {}}};
    CHECK(Acoustics::around({floor, roof, sides[0], sides[1], sides[2], sides[3]}, here) == Acoustics::Place::Room);

    const Level level = meylan();
    CHECK(Acoustics::around(level.boxes, level.player_start + Vec3{0, 1.65f, 0}) == Acoustics::Place::Outside);
    CHECK(Acoustics::around(level.boxes, *level.lolo + Vec3{0, 1.65f, 0}) != Acoustics::Place::Outside);
    CHECK(Acoustics::muffled(level.boxes, *level.lolo + Vec3{0, 1.6f, 0}, level.player_start + Vec3{0, 1.65f, 0}) > 0);
    CHECK((SoundCue{"alarm", {}}.signal() && !SoundCue{"shot", {}}.signal()));
}

// The music comes with the fight, lasts a little after it, and stays with the boss.
void music_follows_the_fight() {
    using Mood = MusicDirector::Mood;
    constexpr float kFrame = 1.0f / 30;
    Game game(meylan());
    MusicDirector music;
    std::map<Mood, float> seconds;
    int changes = 0;
    Controls shoot;
    shoot.shoot = true;
    game.update(shoot, kFrame);
    CHECK(music.follow(game, kFrame) == Mood::Calm);  // nobody is there yet
    bool kidnapped = false;
    for (float t = 0; t < 400 && game.mission()->state() == Mission::State::Playing; t += kFrame) {
        game.update({}, kFrame);
        for (const Hacker& hacker : game.mission()->hackers())  // one wave after the other, but not at once
            if (hacker.alive() && hacker.kind != HackerKind::Boss && std::fmod(t, 25.0f) < kFrame)
                const_cast<Mission*>(game.mission())->shoot(hacker.body.feet() + Vec3{0, 1, 1}, {0, 0, -1}, 2, {999, 999});
        const Mood before = music.mood(), now = music.follow(game, kFrame);
        seconds[now] += kFrame;
        if (now != before) ++changes;
        if (game.mission()->state() != Mission::State::Playing || game.health().down()) CHECK(now == Mood::Calm);
        else if (game.mission()->boss()) CHECK(now == Mood::Boss);
        else if (game.mission()->kidnapper()) CHECK(now == Mood::Fight), kidnapped = true;
        if (game.health().down()) break;
    }
    CHECK(kidnapped || seconds[Mood::Fight] > 0);
    CHECK(music.fights() > 0 && seconds[Mood::Calm] > 5);
    std::printf("Music: %.0f s calm, %.0f s of fight, %.0f s with the boss, %d changes\n", seconds[Mood::Calm], seconds[Mood::Fight], seconds[Mood::Boss], changes);

    // To the boss: all the others are down at once.
    Game last(meylan());
    MusicDirector loud;
    float with_boss = 0;
    for (float t = 0; t < 400 && last.mission()->state() == Mission::State::Playing && with_boss < 5; t += kFrame) {
        last.update({}, kFrame);
        for (const Hacker& hacker : last.mission()->hackers())
            if (hacker.alive() && hacker.kind != HackerKind::Boss)
                const_cast<Mission*>(last.mission())->shoot(hacker.body.feet() + Vec3{0, 1, 1}, {0, 0, -1}, 2, {999, 999});
        const Mood now = loud.follow(last, kFrame);
        if (last.health().down()) break;
        CHECK((now == Mood::Boss) == (last.mission()->boss() != nullptr));
        if (now == Mood::Boss) with_boss += kFrame;
    }
    CHECK(with_boss >= 5);

    Controls again;
    again.restart = true;
    game.update(again, kFrame);
    CHECK(music.follow(game, kFrame) == Mood::Calm && music.fights() == 0);
}

}  // namespace

void sound_tests() {
    sounds_follow_the_story();
    boss_talks();
    voices_have_words();
    walls_change_the_sounds();
    music_follows_the_fight();
}
