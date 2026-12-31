// Sounds and voices.

#include <algorithm>
#include <filesystem>
#include <map>
#include <string>

#include "game/game.h"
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
    Game game(meylan());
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

}  // namespace

void sound_tests() {
    sounds_follow_the_story();
    boss_talks();
    voices_have_words();
}
