#pragma once

#include <optional>
#include <string>
#include <vector>

#include "game/settings.h"

// The first screen, the pause and the options: what is written, and what each choice does.
class Menu {
public:
    enum class Page { Closed, Title, Pause, Options, Multiplayer };
    enum class Action { None, Play, Resume, PlayAgain, GoToTitle, Quit, Host, Join };
    enum class Role { Alone, Host, Guest };  // with other computers, or not

    struct Line {
        enum class Kind { Play, Multiplayer, Host, HostWatches, Mode, Address, Join, Resume, PlayAgain, Options, GoToTitle, Quit, Back, Difficulty, Music, Voices, Noises, Mouse, Image, FullScreen };
        Kind kind;
        std::string name;
        std::string value;          // empty: nothing to choose
        std::optional<float> part;  // from 0 to 1, for the ones with a bar
        bool locked = false;        // not ready yet: seen, but never chosen
    };

    explicit Menu(const Settings& settings = {}) : settings_(settings) { settings_.repair(); }

    void open(Page page);
    void set_role(Role role) { role_ = role; }
    Page page() const { return page_; }
    Page opened_from() const { return before_; }  // the options
    bool is_open() const { return page_ != Page::Closed; }
    std::vector<Line> lines() const;
    int chosen() const { return chosen_; }
    const Settings& settings() const { return settings_; }

    void choose(int line);     // nothing when there is no such line, or when it is locked
    void move(int lines);      // down when positive; from the last one to the first
    void change(int steps);    // the value of the chosen line
    void type(char letter);    // the address, one letter after the other; only the ones it can have
    void erase();              // its last letter
    void slide_to(float part);  // the same, for a line with a bar
    Action press();            // the chosen line
    Action back();

private:
    Page page_ = Page::Closed;
    Page before_ = Page::Title;  // where the options were opened from
    int chosen_ = 0;
    Role role_ = Role::Alone;
    Settings settings_;
};
