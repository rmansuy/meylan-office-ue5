// The menu, the settings and the difficulty.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

#include "core/file_path.h"
#include "game/menu.h"
#include "support.h"
#include "tests.h"

namespace {

using Kind = Menu::Line::Kind;

void choose(Menu& menu, Kind kind) {
    const auto lines = menu.lines();
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
        if (lines[i].kind == kind) return menu.choose(i);
    CHECK(!"this line is on the page");
}

void menu_leads_to_the_game_and_back() {
    Menu menu;
    CHECK(!menu.is_open() && menu.lines().empty() && menu.press() == Menu::Action::None);
    menu.move(1);
    menu.change(1);
    menu.open(Menu::Page::Title);
    CHECK(menu.chosen() == 0 && menu.back() == Menu::Action::None && menu.is_open());
    CHECK(menu.press() == Menu::Action::Play && !menu.is_open());

    menu.open(Menu::Page::Pause);
    CHECK(menu.back() == Menu::Action::Resume && !menu.is_open());
    menu.open(Menu::Page::Pause);
    CHECK(menu.press() == Menu::Action::Resume && !menu.is_open());
    menu.open(Menu::Page::Pause);
    choose(menu, Kind::PlayAgain);
    CHECK(menu.press() == Menu::Action::PlayAgain && !menu.is_open());
    menu.open(Menu::Page::Pause);
    choose(menu, Kind::GoToTitle);
    CHECK(menu.press() == Menu::Action::GoToTitle && menu.page() == Menu::Page::Title);
    choose(menu, Kind::Quit);
    CHECK(menu.press() == Menu::Action::Quit);
}

void options_come_back_where_they_were_opened() {
    for (Menu::Page page : {Menu::Page::Title, Menu::Page::Pause}) {
        Menu menu;
        menu.open(page);
        choose(menu, Kind::Options);
        CHECK(menu.press() == Menu::Action::None && menu.page() == Menu::Page::Options);
        if (page == Menu::Page::Title) menu.back();
        else choose(menu, Kind::Back), menu.press();
        CHECK(menu.page() == page && menu.lines()[menu.chosen()].kind == Kind::Options);
    }
}

void lines_go_round() {
    Menu menu;
    menu.open(Menu::Page::Title);
    menu.move(-1);
    CHECK(menu.chosen() == static_cast<int>(menu.lines().size()) - 1);
    menu.move(1);
    CHECK(menu.chosen() == 0);
    menu.choose(99);
    menu.choose(-1);
    CHECK(menu.chosen() == 0);
}

void other_computers_are_joined_by_their_address() {
    Menu menu;
    menu.open(Menu::Page::Title);
    menu.type('1');
    CHECK(menu.settings().address.empty());  // only on its page
    choose(menu, Kind::Multiplayer);
    CHECK(menu.press() == Menu::Action::None && menu.page() == Menu::Page::Multiplayer);
    // Without an address, keys go over the line that joins, and a click on it starts nothing.
    for (int i = 0; i < 8; ++i) {
        menu.move(i < 5 ? 1 : -1);
        CHECK(!menu.lines()[menu.chosen()].locked);
    }
    for (char letter : std::string("192.168 x/1.12")) menu.type(letter);
    CHECK(menu.settings().address == "192.1681.12" && menu.press() == Menu::Action::Join && menu.is_open());
    while (!menu.settings().address.empty()) menu.erase();
    menu.erase();
    CHECK(!menu.lines()[menu.chosen()].locked);
    for (int i = 0; i < 40; ++i) menu.type('1');
    CHECK(menu.settings().address.size() == Settings::kLongestAddress);
    CHECK(menu.back() == Menu::Action::None && menu.page() == Menu::Page::Title && menu.lines()[menu.chosen()].kind == Kind::Multiplayer);
    menu.press();
    choose(menu, Kind::Host);
    CHECK(menu.press() == Menu::Action::Host && !menu.is_open());
}

void a_guest_cannot_start_again() {
    Menu menu;
    menu.set_role(Menu::Role::Guest);
    menu.open(Menu::Page::Pause);
    for (const Menu::Line& line : menu.lines()) CHECK(line.kind != Kind::PlayAgain);
    choose(menu, Kind::GoToTitle);
    CHECK(menu.press() == Menu::Action::GoToTitle);
}

void values_change_and_stop() {
    Menu menu;
    menu.open(Menu::Page::Options);
    choose(menu, Kind::Music);
    menu.change(100);
    CHECK(menu.settings().music == Settings::kLoudest && menu.lines()[menu.chosen()].part == 1);
    menu.slide_to(0);
    CHECK(menu.settings().music == 0 && menu.lines()[menu.chosen()].value == "OFF");
    menu.slide_to(0.52f);
    CHECK(menu.settings().music == 5 && menu.press() == Menu::Action::None && menu.settings().music == 5);
    choose(menu, Kind::Mouse);
    menu.slide_to(-3);
    CHECK(menu.settings().mouse == Settings::kSlowest);
    menu.slide_to(1);
    CHECK(menu.settings().mouse == Settings::kFastest && menu.lines()[menu.chosen()].value == "3.0");
    choose(menu, Kind::Difficulty);
    menu.press();
    CHECK(menu.settings().difficulty == Difficulty::Hard);
    menu.press();
    CHECK(menu.settings().difficulty == Difficulty::Easy);
    menu.change(-1);
    CHECK(menu.settings().difficulty == Difficulty::Hard);
    choose(menu, Kind::Image);
    menu.change(-2);
    CHECK(menu.lines()[menu.chosen()].value == "FULL");
    menu.slide_to(0);  // no bar on this one
    CHECK(menu.lines()[menu.chosen()].value == "FULL");
    choose(menu, Kind::FullScreen);
    menu.press();
    CHECK(menu.settings().full_screen);
}

void settings_are_kept() {
    const std::string path = (std::filesystem::temp_directory_path() / "meylan_settings_test.txt").string();
    std::filesystem::remove(path);
    CHECK(Settings::load(path) == Settings());
    Settings mine;
    mine.music = 0;
    mine.voices = 4;
    mine.noises = 3;
    mine.mouse = 17;
    mine.image = 2;
    mine.full_screen = true;
    mine.difficulty = Difficulty::Hard;
    mine.save(path);
    CHECK(Settings::load(path) == mine);
    std::ofstream(path) << "music 900\nmouse -4\nimage 77\ndifficulty 12\nvoices loud\nnothing\n";
    const Settings read = Settings::load(path);
    CHECK(read.music == Settings::kLoudest && read.mouse == Settings::kSlowest && read.image == 3 && read.difficulty == Difficulty::Hard && read.voices == Settings().voices);
    std::filesystem::remove(path);
}

// The first wound of someone who stays in the open, in the first story where there is one.
void harder_hurts_more() {
    float health[3], walked[3] = {};
    for (int level = 0; level < 3; ++level) {
        health[level] = Health::kFull;
        for (std::uint32_t seed = 1; seed <= 8 && health[level] == Health::kFull; ++seed) {
            Game game(meylan(), seed);
            game.set_difficulty(static_cast<Difficulty>(level));
            Controls again;
            again.restart = true;  // the difficulty stays
            game.update(again, kStep);
            while (game.health().wounds() == 0 && !game.lost()) {
                game.update({}, kStep);
                for (const Hacker& hacker : game.mission()->hackers()) walked[level] = std::max(walked[level], hacker.speed);
            }
            const int wounds = std::max(1, game.health().wounds());  // two can come at the same time
            health[level] = Health::kFull - (Health::kFull - game.health().left()) / static_cast<float>(wounds);
        }
    }
    CHECK(health[0] == 93 && health[1] == 86 && health[2] == 82);  // a bullet of 14
    CHECK(walked[0] > 0 && walked[2] > walked[0]);
}

// As on a computer whose user has a name with an accent, and who never played.
void files_with_accents() {
    const auto folder = std::filesystem::temp_directory_path() / file_path("meylan-R\u00e9mi");
    std::filesystem::remove_all(folder);
    const std::u8string wide = (folder / "new" / "settings.txt").u8string();
    const std::string path(wide.begin(), wide.end());
    Settings chosen;
    chosen.music = 3;
    chosen.save(path);
    CHECK(Settings::load(path).music == 3);
    std::filesystem::copy("Content/Data", folder / "Data", std::filesystem::copy_options::recursive);
    const std::u8string map = (folder / "Data" / "meylan.map").u8string();
    CHECK(Level::load(std::string(map.begin(), map.end())).lolo.has_value());
    std::filesystem::remove_all(folder);
}

}  // namespace

void menu_tests() {
    menu_leads_to_the_game_and_back();
    options_come_back_where_they_were_opened();
    lines_go_round();
    other_computers_are_joined_by_their_address();
    a_guest_cannot_start_again();
    values_change_and_stop();
    settings_are_kept();
    harder_hurts_more();
    files_with_accents();
}
