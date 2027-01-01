#include "game/surface.h"

#include <iterator>

namespace {

constexpr const char* kNames[] = {"none", "carpet", "wood", "plaster", "metal", "concrete", "fabric", "grass", "tiles", "asphalt", "lino", "paint"};
static_assert(std::size(kNames) == static_cast<std::size_t>(Relief::Count));

constexpr const char* kGlows[] = {"none", "lamp", "led", "code", "desktop", "alert", "exit"};
static_assert(std::size(kGlows) == static_cast<std::size_t>(Glow::Count));

constexpr const char* kPosters[] = {"none", "alps", "phishing", "password", "lock", "coffee"};
static_assert(std::size(kPosters) == static_cast<std::size_t>(Poster::Count));

// The value of an enumeration with this name.
template <typename Value, std::size_t count>
std::optional<Value> find(const char* const (&names)[count], const std::string& name) {
    for (std::size_t i = 0; i < count; ++i)
        if (name == names[i]) return static_cast<Value>(i);
    return std::nullopt;
}

}  // namespace

const char* relief_name(Relief relief) { return kNames[static_cast<std::size_t>(relief)]; }
std::optional<Relief> relief_from(const std::string& name) { return find<Relief>(kNames, name); }

const char* glow_name(Glow glow) { return kGlows[static_cast<std::size_t>(glow)]; }
std::optional<Glow> glow_from(const std::string& name) { return find<Glow>(kGlows, name); }

const char* poster_name(Poster poster) { return kPosters[static_cast<std::size_t>(poster)]; }
std::optional<Poster> poster_from(const std::string& name) { return find<Poster>(kPosters, name); }
