// The player's own copy of the game: what is chosen, whether it is right, and in plain words what is wrong with it. Reads only, never writes into it.
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "game_file.h"
struct DiscChd;
namespace tmx::ui {
namespace fs = std::filesystem;
constexpr bool kFetches = true;                                       // the setup offers to download what is missing (fetch.h)
const GameFile& with_update();                                        // the game as its update makes it: by this the setup knows an update, whichever version this process goes by. Without one the only one there is
bool optional_update();                                               // the game is made with the update when the player has it, and as it is on the disc when not (game_update.txt)
bool without_update();                                                // the game has no update (game.txt), and nothing is said about one. A game that has one needs it
struct Package { fs::path at; std::string title, label, version, needs, sum; uint64_t bytes = 0, should = 0; bool patch = false; };      // what the open header of an update package says (.pkg). version: the one it brings, "01.04"; needs: the one that has to be there first, empty = none; sum: its own SHA-1, over everything but the last 32 bytes; should: how long it is when it is whole
struct Found { bool ok = false, lacks = false, warning = false, bare = false, packed = false; int missing = 0; std::string message; fs::path at; bool image = false; uint64_t bytes = 0; std::vector<Package> packages; std::string id, help, version; };      // lacks: a file that the game needs is not there (GameFile::needed), a repair does not bring it. missing: so many others are not there, and the game can be played all the same (GameFile::stand_ins; warning is true then). at: the folder that holds PS3_GAME (disc), PARAM.SFO (update), or the file. packages: the update is not installed yet, these are its steps in their order. id: whose it is, as far as that can be read. help: what the player can do, where message only says what is wrong. bare, packed: RPCS3 without system software, and still in its archive (one_folder.h)
Found check_disc(const fs::path&);                                    // a folder with PS3_GAME (or PS3_GAME itself, or its USRDIR), or a decrypted disc image
Found check_update(const fs::path&);                                  // the installed update: the folder with the game's title id, or one above it, or RPCS3's folder; or a folder with its packages
bool read_package(const fs::path&, Package&);                         // false: this is no PlayStation 3 package. Reads only the header and the end
struct Steps { std::vector<Package> use; std::vector<std::string> missing; std::string cut; }; Steps steps_of(const std::vector<Package>&);      // of these packages the ones that lead from the disc's version to the last one; which versions are missing; what is wrong with one that is not whole
std::vector<Package> packages_in(const fs::path&, int depth = 3, std::vector<fs::path>* broken = nullptr);     // all packages in a folder and a little below it, of any game
std::string short_version(const std::string&);                        // "01.23" -> "1.23"
struct Decrypted { fs::path rpcs3, firmware; std::vector<fs::path> files; std::string system; bool update = false; };      // rpcs3: it decrypts; else all files are there already, in the order of GameFile::plain(). system: the version of its system software, "4.93"; empty = not known. update: the files are those of the version with the update, where there are two
Found check_decryption(const fs::path&, Decrypted* out = nullptr);    // rpcs3.exe (or its folder), or a folder with files that are decrypted already
std::string tested_systems(const char* between = " and ");            // "4.92 and 4.93"
bool tested_system(const std::string& version);                       // the port was made and tested with it
enum class Library { AS_TESTED, SAME, OTHER, NONE };                  // SAME: only the number of the version in it is another one; bytes is then as it was tested. OTHER: a library, but of another make: it may work. NONE: this is no decrypted library
Library library_kind(std::string& bytes, const std::string& sha);
std::vector<fs::path> usual_places();                                // folders that people put RPCS3 into: the drives, desktop, documents and so on
fs::path rpcs3_of_player(const std::vector<fs::path>& places, const fs::path& not_below);      // rpcs3.exe of the one the player uses for this game: the one with the newest saved game of it; none has one: the first. not_below: our own copy does not count
// The hard disk of an RPCS3, its folder dev_hdd0: updates, DLC and their licences lie in it, and games of the PlayStation Store as a whole. An optional line of the setup; the runtime takes from it what it needs (runtime/src/brought.cpp)
struct Drive { fs::path at; bool game = false, fits = false; std::string update; int content = 0, licences = 0; bool any() const { return game || !update.empty() || content || licences; } };      // what is in it for this game. game: the whole of it; update: its version, "01.04", fits: the one that the port is made with; content: folders with DLC; licences: .rap files
fs::path drive_at(const fs::path&);                                   // the folder dev_hdd0 that belongs to what was chosen: rpcs3.exe or its folder (wherever RPCS3 was told to keep it), dev_hdd0, a folder in it, or the one above it. Empty: none
Drive look_at_drive(const fs::path& dev_hdd0); Found check_drive(const fs::path&);
std::vector<fs::path> all_rpcs3(const std::vector<fs::path>& places, const fs::path& not_below = {});      // every rpcs3.exe there, and those that this user of Windows has started before, wherever they lie
fs::path find_drive(const std::vector<fs::path>& rpcs3s);             // the first of their hard disks that has something for this game: one with the right update if there is one. Empty: none
fs::path find_rpcs3(const std::vector<fs::path>& beside);               // next to what was chosen, and where people put it
const char* rpcs3_help(bool there);                                  // why RPCS3 is needed and what to do; there: only its system software is not right
fs::path rpcs3_game(const fs::path& rpcs3_exe);                       // where RPCS3 has noted that the game lies (config/games.yml); empty = it does not know it
fs::path rpcs3_drive(const fs::path& rpcs3_exe, const char* device);  // "/dev_hdd0/" or "/dev_flash/": where the player told RPCS3 to keep it
std::map<std::string, std::string> read_sfo(const std::string& bytes);
std::string sha1_of(const fs::path&, const std::function<bool(uint64_t)>& step = {}, uint64_t without = 0);        // small letters; empty = cannot be read, or stopped. without: so many bytes at the end are left out
struct Entry { std::wstring name; unsigned long attributes = 0, tag = 0; uint64_t bytes = 0; bool folder() const, link() const, away() const; };      // link: a junction or a symbolic link; away: only in the cloud (OneDrive), reading it would fetch it
unsigned long list_folder(const fs::path&, std::vector<Entry>&);      // one folder, also behind very long names; 0, or the error of Windows
std::wstring far_name(const fs::path&);                               // the form in which Windows takes names of any length
bool too_long(const fs::path& folder, size_t longest_below);          // the names in it would be longer than Windows allows this program
std::string utf8(const fs::path&);
bool has_old_folders(const fs::path& data);                           // one of the folders that game.txt calls `renamed` is there under its old name
std::vector<std::string> take_over_folders(const fs::path& data);     // gives them their names of today, so that nothing that an older version of the port has made is made again. What was done or could not be done, for the log. Overwrites nothing
struct Image {                                                        // a disc image (ISO 9660, files in several pieces as PS3 discs have them), as it is or packed as a CHD (chd.h). What is in the file counts, not its name
    struct Piece { uint64_t at, bytes; }; struct File { std::string path; uint64_t bytes; std::vector<Piece> pieces; }; std::vector<File> files; std::string error;
    ~Image(); bool open(const fs::path&, bool only_head = false); const File* find(const std::string& path) const; bool read(const File&, uint64_t at, void* to, size_t bytes);
    uint64_t size = 0;                                                // of the image; of a CHD, unpacked
    uint64_t end = 0;                                                 // where the last file ends: a shorter image is not complete. only_head: just what lies directly in the disc and in PS3_GAME, for a quick look at whose it is
private:
    void* handle = nullptr; DiscChd* chd = nullptr; bool head = false, wide = false; void close(); bool raw(uint64_t at, void* to, size_t bytes); bool folder(uint32_t sector, uint32_t bytes, const std::string& path, int depth);
};
// What the texts say about the game: all of it comes from game.txt
const std::string& title_id(); std::string update_number(), system_number();      // "1.23", "4.56"
std::string in_words(size_t n); std::string listed(const std::vector<std::string>&);      // "five"; "a, b and c"
bool store_edition(const fs::path& folder, Found&);                  // the game as the PlayStation Store sells it, installed (PARAM.SFO and USRDIR, no PS3_GAME): another program, so it cannot be used. true: it is that, and the message says so
bool other_edition(const std::string& title);                         // a disc of this title is another edition of the game
std::wstring program_name();                                          // the name of the port's program, without .exe
}
