// The host who does not play: the game waits for the others, and the host watches them.

#include <algorithm>
#include <cmath>
#include <filesystem>

#include "game/guest.h"
#include "game/host.h"
#include "game/menu.h"
#include "game/sound_director.h"
#include "game/spectator.h"
#include "support.h"
#include "tests.h"

namespace {

float far(Vec3 a, Vec3 b) { return std::sqrt(dot(a - b, a - b)); }

// A room with a wall in the middle and a name on each side, and a place outside.
Level rooms() {
    Level level;
    level.boxes = {{{-30, -1, -20}, {40, 0, 20}, {}}, {{-10, 3, -5}, {10, 4, 5}, {}}, {{-0.1f, 0, -5}, {0.1f, 3, 5}, {}}};
    level.labels = {{"SERVER\nROOM", {-2, 0, 0}, 0, 0.2f, {}}, {"CAFETERIA", {2, 0, 0}, 0, 0.2f, {}}};
    level.player_start = {-1, 0.02f, 2};
    return level;
}

void nothing_happens_without_players() {
    for (Mode mode : {Mode::Mission, Mode::Deathmatch, Mode::Hunt}) {
        Game game(meylan(), 1, mode);
        game.only_watch();
        for (int i = 0; i < 60; ++i) game.update({}, kStep);
        CHECK(game.empty() && game.elapsed() == 0 && !game.over());
        // The first number stays free, and the game starts again for the first guest.
        const std::uint32_t story = game.story();
        CHECK(game.join() == 1 && game.story() > story && !game.empty() && game.join() == 2);
        CHECK(game.players()[0].gone() && !game.players()[1].gone());
        if (game.hunt()) CHECK(game.hunt()->is_lolo(1) && !game.hunt()->here(0));
        if (game.match()) CHECK(!game.match()->waiting() && game.match()->ranking().size() == 2);
        for (int i = 0; i < 60; ++i) game.update({}, kStep);
        CHECK(game.elapsed() > 0.9f && !game.over());
        // Another game does not bring the host back.
        Controls again;
        again.restart = true;
        game.update(again, kStep);
        CHECK(game.players()[0].gone() && !game.players()[2].gone());
        game.leave(1);
        game.leave(2);
        const float before = game.elapsed();
        game.update({}, kStep);
        CHECK(game.empty() && game.elapsed() == before && !game.over());
    }
}

void the_guests_play_without_the_host() {
    Game here(meylan(), 3, Mode::Deathmatch), there(meylan(), 9);
    here.only_watch();
    Host host(here);
    Guest guest(there);
    const int number = host.join();
    Controls ahead;
    ahead.advance = 1;
    for (int i = 0; i < 60; ++i) {
        host.play(ahead, kStep);  // the keys of the host move nobody
        for (const auto& [player, packet] : host.packets()) guest.hear(packet);
        guest.play({}, kStep);
        host.hear(number, guest.packet());
    }
    CHECK(number == 1 && &there.me() == &there.players()[1] && there.players()[0].gone() && here.players()[0].gone());
    CHECK(far(here.players()[1].feet(), there.players()[1].feet()) < 0.1f);
}

void goes_from_one_to_the_next() {
    Game game(rooms(), 1, Mode::Deathmatch);
    game.only_watch();
    Spectator spectator;
    spectator.follow(game, {}, kStep);
    CHECK(!spectator.sees_somebody());
    for (int i = 0; i < 3; ++i) game.join();
    const auto watched = [&] { return &game.me() - game.players().data(); };
    spectator.follow(game, {}, kStep);
    CHECK(spectator.sees_somebody() && watched() == 1);
    for (int expected : {2, 3, 1}) {
        spectator.follow(game, {.next = 1, .player = {}, .fly = {}}, kStep);
        CHECK(watched() == expected);
    }
    spectator.follow(game, {.next = -1, .player = {}, .fly = {}}, kStep);
    CHECK(watched() == 3);
    spectator.follow(game, {.player = 2, .fly = {}}, kStep);
    CHECK(watched() == 2);
    for (int nobody : {0, 7, -4}) spectator.follow(game, {.player = nobody, .fly = {}}, kStep);
    CHECK(watched() == 2);
    game.leave(2);
    spectator.follow(game, {}, kStep);
    CHECK(watched() == 3 && far(spectator.camera().position, game.camera().position) < 0.01f);
}

void looks_from_three_places() {
    Game game(rooms(), 1);
    game.only_watch();
    game.join();
    Spectator spectator;
    spectator.follow(game, {}, kStep);
    CHECK(spectator.view() == Spectator::View::Eyes && far(spectator.camera().position, game.camera().position) < 0.01f);
    // From behind, but never through a wall.
    Controls turn;
    for (float yaw : {0.0f, 1.5f, 3.1f, 4.6f}) {
        turn.turn = std::remainder(yaw - game.camera().yaw, 6.2831853f);
        game.update(turn, kStep);
        Spectator behind;
        behind.follow(game, {.player = {}, .change_view = true, .fly = {}}, kStep);
        CHECK(behind.view() == Spectator::View::Behind);
        const Vec3 place = behind.camera().position;
        CHECK(far(place, game.camera().position) < 2.7f);
        for (const Box& wall : game.solids()) CHECK(!wall.overlaps(place, place));
    }
    // Free: the orders move the camera, and nobody else.
    for (int i = 0; i < 2; ++i) spectator.follow(game, {.player = {}, .change_view = true, .fly = {}}, kStep);
    const Vec3 before = spectator.camera().position, feet = game.feet();
    Spectator::Orders orders;
    orders.fly.advance = 1;
    orders.fly.look_up = 9;
    for (int i = 0; i < 60; ++i) spectator.follow(game, orders, kStep);
    CHECK(spectator.view() == Spectator::View::Free && far(spectator.camera().position, before) > 5 && far(game.feet(), feet) == 0);
    CHECK(spectator.camera().pitch < 1.6f);
}

void tells_where_they_are() {
    const Game game(rooms(), 1);
    CHECK(Spectator::place(game, Player({-1, 0, 2}, 0, 0)) == "SERVER ROOM");
    CHECK(Spectator::place(game, Player({0.5f, 0, 0}, 0, 0)) == "CAFETERIA");
    CHECK(Spectator::place(game, Player({-0.5f, 0, 0}, 0, 0)) == "SERVER ROOM");
    CHECK(Spectator::place(game, Player({30, 0, 0}, 0, 0)) == "OUTSIDE");
    CHECK(Spectator::place(game, Player({0, 0, 0}, 0, 50)) == "IN THE AIR");
    Level house = rooms();
    house.labels.clear();
    house.boxes.push_back({{-10, 7, -5}, {10, 8, 5}, {}});
    CHECK(Spectator::place(Game(house, 1), Player({1, 4, 0}, 0, 0)) == "FLOOR 1");
}

void counts_what_each_one_does() {
    Game game(meylan(), 1, Mode::Hunt);
    game.only_watch();
    game.join();
    game.join();
    CHECK(game.tally(1).kills == 0 && game.tally(1).falls == 0 && game.tally(99).kills == 0);
    // Nobody defends Lolo: the hackers of the game make them fall.
    for (int i = 0; i < 120 * 60 && !game.hunt()->lolo_down(); ++i) game.update({}, kStep);
    CHECK(game.hunt()->lolo_down() && game.tally(1).falls == 1 && game.tally(2).falls == 0);
    Controls again;
    again.restart = true;
    game.update(again, kStep);
    CHECK(game.tally(1).falls == 0);
}

void another_player_makes_no_noise() {
    Game game(rooms(), 1, Mode::Deathmatch);
    game.only_watch();
    game.join();
    game.join();
    SoundDirector director;
    game.update({}, kStep);
    game.watch(1);
    director.listen(game, kStep, false);
    std::vector<Controls> all(3);
    all[2].shoot = true;
    for (int i = 0; i < 200; ++i) all[2].shoot = i % 30 == 0, game.play(all, kStep);
    director.listen(game, kStep, false);
    game.watch(2);  // who has shot many times
    all[2].shoot = false;
    game.play(all, kStep);
    const auto cues = director.listen(game, kStep, false);
    CHECK(std::none_of(cues.begin(), cues.end(), [&](const SoundCue& cue) { return cue.name == game.arsenal().spec().sound; }));
}

void is_chosen_in_the_menu() {
    Menu menu;
    menu.open(Menu::Page::Multiplayer);
    menu.choose(1);
    CHECK(menu.lines()[1].kind == Menu::Line::Kind::HostWatches && !menu.settings().host_watches);
    CHECK(menu.press() == Menu::Action::None && menu.settings().host_watches);
    menu.change(1);
    CHECK(!menu.settings().host_watches);
    menu.change(-1);
    const std::string path = (std::filesystem::temp_directory_path() / "meylan_spectator.txt").string();
    menu.settings().save(path);
    CHECK(Settings::load(path) == menu.settings());
    std::filesystem::remove(path);
}

}  // namespace

void spectator_tests() {
    nothing_happens_without_players();
    the_guests_play_without_the_host();
    goes_from_one_to_the_next();
    looks_from_three_places();
    tells_where_they_are();
    counts_what_each_one_does();
    another_player_makes_no_noise();
    is_chosen_in_the_menu();
}
