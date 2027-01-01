#pragma once

#include <filesystem>
#include <string>

// The path of a file, from a text in UTF-8. Windows needs it: there, a plain text is read
// with the alphabet of the computer, and a folder with an accent is not found.
std::filesystem::path file_path(const std::string& utf8);
