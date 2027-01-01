#pragma once

#include <optional>
#include <string>

// The small bumps of a surface; each one but None has a picture in data/surfaces.
enum class Relief { None, Carpet, Wood, Plaster, Metal, Concrete, Fabric, Grass, Tiles, Asphalt, Lino, Paint, Count };

const char* relief_name(Relief relief);
std::optional<Relief> relief_from(const std::string& name);

// The light a surface makes by itself. From Code on, it is a lit screen, with a picture in data/screens.
enum class Glow { None, Lamp, Led, Code, Desktop, Alert, Exit, Count };

const char* glow_name(Glow glow);
std::optional<Glow> glow_from(const std::string& name);

// The picture on the two large sides of a thin block; each one but None is in data/posters.
enum class Poster { None, Alps, Phishing, Password, Lock, Coffee, Count };

const char* poster_name(Poster poster);
std::optional<Poster> poster_from(const std::string& name);

// How a surface sends the light back, and the light it makes.
struct Surface {
    float roughness = 0.8f;  // 0: a mirror
    float metallic = 0;      // 1: a bare metal
    Relief relief = Relief::None;
    Glow glow = Glow::None;
    Poster poster = Poster::None;
};
