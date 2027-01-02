// game.txt: what the kit has to know about a game. The build puts the text itself into the program (build/made/game_text.cpp, by tools/game_file.py), here it is read again. The scripts have the same reader
// in Python, where the names and forms are explained; tests/game_file holds both against each other. Knows nothing of the runtime: the setup, the runtime and tests use it alike.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
namespace tmx {
extern const char* const kGameText;                                   // build/made/game_text.cpp
extern const char* const kGameTextUpdate;                             // the same game made from its update (game_update.txt), nullptr: there is only one
extern const char* const kGameListsUpdate[];
extern const bool kGameUpdateFirst;                                   // built with PORT_UPDATE=1, for a developer's program that has only that version's code in it
extern const char* const kGameLists[];                                 // the same file: what lists each program has, "62 hooks, no patches", as they were when this was built
struct GameFile {
    struct Sized { uint64_t bytes = 0; std::string path; }; struct Package { std::string version; uint64_t bytes = 0; std::string sha1; }; struct Renamed { std::string before, now; };
    struct StandIn { std::string path, from; uint64_t bytes = 0; };      // what takes the place of `path` when a copy of the disc lacks it: another file of the disc (from), or so many zeros (stand_in.h)
    struct Plain { std::string name, file, sha1, place_of, from; uint64_t bytes = 0; };      // something that is decrypted: where it lies then, its sum; from: its path in the disc, the update or the system (place_of says which)
    struct Program : Plain { std::string start, code, spu, hooks, patches; }; struct Library : Plain { uint32_t place = 0, imports_from = 0; };
    std::string title, title_id, program, short_name, version, icon, edition, edition_short, what_to_bring, lost_by_leaving, copy_size; std::vector<std::string> other_editions, sounds_like;
    std::vector<Program> programs; std::vector<Library> libraries; std::vector<Plain> data; std::string system_version;
    bool has_update = false; std::string update_version; std::vector<Sized> update_must_have; std::vector<Package> packages; uint64_t longest_name = 0, installs = 0; std::vector<Sized> samples; std::vector<std::string> needed; std::vector<StandIn> stand_ins;      // in the order in which they are tried for one path: first what is borrowed
    std::string states, places, sizes, natives, repairs, images; std::vector<std::string> not_in_picture, second_cache, sound_threads; std::vector<Renamed> renamed; std::vector<std::pair<std::string, std::string>> start;      // start: what the game is told at every start, if nobody says something else
    std::vector<const Plain*> plain() const { std::vector<const Plain*> v; for (auto& x : programs) v.push_back(&x); for (auto& x : libraries) v.push_back(&x); for (auto& x : data) v.push_back(&x); return v; }      // everything that is decrypted, in this order
    std::vector<std::string> program_files() const { std::vector<std::string> v; for (auto& x : programs) v.push_back(x.file); return v; }      // shaders are looked for in all of them
    bool on_hard_disk() const { return !programs.empty() && programs[0].place_of == "disc" && programs[0].start.starts_with("/dev_hdd0/game/" + title_id + "/"); }      // a game of the PlayStation Store that lies on the console's hard disk as a whole, with its update and DLC in the same folder (PARAM.SFO: CATEGORY = HG). "disc" is that folder then, and there is no /dev_bdvd
    const Program* program_named(std::string_view n) const { for (auto& x : programs) if (x.name == n) return &x; return nullptr; }
};
std::string read_game_file(std::string_view text, GameFile& out, std::string* dump = nullptr);       // empty: right. Else what is wrong, with its line: "game.txt, line 7: ...". dump: what was understood, one line each, for the test
std::string game_file_schema();                                       // the table of sections and names, for the test
const GameFile& game_file();                                          // the one that this process goes by: of the disc, or with the update (TMX_GAME_VERSION=disc or update, else what play_version said, else the disc's). The build has checked the text; should it be wrong all the same, the program says so and ends with 3
bool can_update();                                                    // there are two versions, and the player's files decide which one is made
const GameFile& version_of(bool update);                              // one of the two, whichever this process goes by
bool plays_update();                                                  // game_file() is the one with the update, in a program that has both
void play_version(bool update);                                       // from now on. Only while no other thread asks: the setup's steps, and the start
extern void (*game_file_tell)(const char* what);                      // how it says so where nobody reads stderr: a message box. Tests put something else there
std::string folder_of_game();                                         // "/dev_hdd0/game/TITLE_ID"
}
