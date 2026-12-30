// The place of the saved games, and what the player puts into the folder "updates or DLC" (brought.cpp). main.cpp calls both once, after paths.user is known and before the game reads or writes a file.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
namespace tmx::rt {
void saves_place();                                                   // TMX_SAVES
void content_place();                                                 // TMX_CONTENT
struct BroughtPackage { std::filesystem::path at; std::string title, content, folder, version, needs, sum; uint64_t bytes = 0, should = 0; bool patch = false; };      // what the open head of a package says. patch: an update of the game, not DLC
bool read_package(const std::filesystem::path&, BroughtPackage&);     // false: this is no PlayStation 3 package
}
