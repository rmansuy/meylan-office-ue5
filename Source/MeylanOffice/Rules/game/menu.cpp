#include "game/menu.h"

#include <cmath>
#include <iterator>

namespace {

using Kind = Menu::Line::Kind;

Menu::Line loudness(Kind kind, const char* name, int value) {
    return {kind, name, value ? std::to_string(value) : "OFF", static_cast<float>(value) / Settings::kLoudest};
}

const char* name_of(Mode mode) {
    switch (mode) {
        case Mode::Deathmatch: return "DEATHMATCH";
        case Mode::Hunt: return "LOLO AGAINST THE HACKERS";
        case Mode::Rescue: return "LOLO AND RORO";
        default: return "PROTECT LOLO";
    }
}

int around(int value, int count) { return ((value % count) + count) % count; }

}  // namespace

void Menu::open(Page page) {
    page_ = page;
    chosen_ = 0;
}

std::vector<Menu::Line> Menu::lines() const {
    const Line difficulty{Kind::Difficulty, "DIFFICULTY", DifficultySpec::of(settings_.difficulty).name, {}};
    switch (page_) {
        case Page::Closed: return {};
        case Page::Title:
            return {{Kind::Play, "PLAY", "", {}}, {Kind::Multiplayer, "MULTIPLAYER", "", {}}, difficulty,
                    {Kind::Options, "OPTIONS", "", {}}, {Kind::Quit, "QUIT", "", {}}};
        case Page::Multiplayer:
            // The difficulty is the one of the hackers: there are none in a deathmatch.
            return {{Kind::Host, "HOST A GAME", "", {}}, {Kind::HostWatches, "THE HOST", settings_.host_watches ? "ONLY WATCHES" : "PLAYS TOO", {}}, {Kind::Mode, "MODE", name_of(settings_.mode), {}},
                    {Kind::Difficulty, difficulty.name, settings_.mode == Mode::Deathmatch ? "NO HACKERS" : difficulty.value, {}, settings_.mode == Mode::Deathmatch},
                    {Kind::Address, "ADDRESS TO JOIN", settings_.address + "_", {}}, {Kind::Join, "JOIN", settings_.address.empty() ? "TYPE THE ADDRESS" : "", {}, settings_.address.empty()}, {Kind::Back, "BACK", "", {}}};
        case Page::Pause:
            // Only the computer that decides can start again in the middle of a game.
            if (role_ == Role::Guest) return {{Kind::Resume, "RESUME", "", {}}, {Kind::Options, "OPTIONS", "", {}}, {Kind::GoToTitle, "LEAVE THE GAME", "", {}}, {Kind::Quit, "QUIT", "", {}}};
            return {{Kind::Resume, "RESUME", "", {}}, {Kind::Options, "OPTIONS", "", {}}, {Kind::PlayAgain, "START AGAIN", "", {}},
                    {Kind::GoToTitle, "TITLE SCREEN", "", {}}, {Kind::Quit, "QUIT", "", {}}};
        case Page::Options: break;
    }
    const int drawn = Settings::kImages[settings_.image];
    const std::string tenths = std::to_string(settings_.mouse / 10) + "." + std::to_string(settings_.mouse % 10);
    return {difficulty,
            loudness(Kind::Music, "MUSIC", settings_.music),
            loudness(Kind::Voices, "VOICES", settings_.voices),
            loudness(Kind::Noises, "NOISES", settings_.noises),
            {Kind::Mouse, "MOUSE SPEED", tenths, static_cast<float>(settings_.mouse - Settings::kSlowest) / (Settings::kFastest - Settings::kSlowest)},
            {Kind::Image, "IMAGE", drawn ? std::to_string(drawn) + "p" : "FULL", {}},
            {Kind::FullScreen, "FULL SCREEN", settings_.full_screen ? "ON" : "OFF", {}},
            {Kind::Back, "BACK", "", {}}};
}

void Menu::choose(int line) {
    const auto all = lines();
    if (line >= 0 && line < static_cast<int>(all.size()) && !all[line].locked) chosen_ = line;
}

void Menu::move(int steps) {
    if (!is_open()) return;
    const auto all = lines();
    do chosen_ = around(chosen_ + steps, static_cast<int>(all.size()));
    while (all[chosen_].locked);
}

void Menu::change(int steps) {
    if (!is_open()) return;
    switch (lines()[chosen_].kind) {
        case Kind::Difficulty: settings_.difficulty = static_cast<Difficulty>(around(static_cast<int>(settings_.difficulty) + steps, static_cast<int>(Difficulty::Count))); break;
        case Kind::Mode: settings_.mode = static_cast<Mode>(around(static_cast<int>(settings_.mode) + steps, static_cast<int>(Mode::Count))); break;
        case Kind::HostWatches: settings_.host_watches = !settings_.host_watches; break;
        case Kind::Music: settings_.music += steps; break;
        case Kind::Voices: settings_.voices += steps; break;
        case Kind::Noises: settings_.noises += steps; break;
        case Kind::Mouse: settings_.mouse += steps; break;
        case Kind::Image: settings_.image = around(settings_.image + steps, static_cast<int>(std::size(Settings::kImages))); break;
        case Kind::FullScreen: settings_.full_screen = !settings_.full_screen; break;
        default: break;
    }
    settings_.repair();
}

void Menu::type(char letter) {
    if (page_ != Page::Multiplayer || !Settings::in_address(letter) || settings_.address.size() == Settings::kLongestAddress) return;
    settings_.address += letter;
    for (int i = 0; i < static_cast<int>(lines().size()); ++i)
        if (lines()[i].kind == Kind::Join) chosen_ = i;  // Enter is enough afterwards
}

void Menu::erase() {
    if (page_ != Page::Multiplayer || settings_.address.empty()) return;
    settings_.address.pop_back();
    while (lines()[chosen_].locked) --chosen_;
}

void Menu::slide_to(float part) {
    if (!is_open()) return;
    const Line line = lines()[chosen_];
    if (!line.part) return;
    const float range = line.kind == Kind::Mouse ? Settings::kFastest - Settings::kSlowest : Settings::kLoudest;
    change(static_cast<int>(std::lround((part - *line.part) * range)));
}

Menu::Action Menu::press() {
    if (!is_open()) return Action::None;
    const auto leave = [this](Action action) {
        open(Page::Closed);
        return action;
    };
    switch (lines()[chosen_].kind) {
        case Kind::Play: return leave(Action::Play);
        case Kind::Host: return leave(Action::Host);
        case Kind::Join: return settings_.address.empty() ? Action::None : Action::Join;  // the menu stays until the other computer answers
        case Kind::Multiplayer: open(Page::Multiplayer); return Action::None;
        case Kind::Resume: return leave(Action::Resume);
        case Kind::PlayAgain: return leave(Action::PlayAgain);
        case Kind::GoToTitle: open(Page::Title); return Action::GoToTitle;
        case Kind::Quit: return Action::Quit;
        case Kind::Back: return back();
        case Kind::Options:
            before_ = page_;
            open(Page::Options);
            return Action::None;
        case Kind::Difficulty:
        case Kind::Mode:
        case Kind::HostWatches:
        case Kind::Image:
        case Kind::FullScreen: change(1); return Action::None;
        default: return Action::None;
    }
}

Menu::Action Menu::back() {
    if (page_ == Page::Pause) {
        open(Page::Closed);
        return Action::Resume;
    }
    if (page_ == Page::Options || page_ == Page::Multiplayer) {
        const Kind from = page_ == Page::Options ? Kind::Options : Kind::Multiplayer;
        open(page_ == Page::Options ? before_ : Page::Title);
        for (int i = 0; i < static_cast<int>(lines().size()); ++i)
            if (lines()[i].kind == from) chosen_ = i;
    }
    return Action::None;
}
