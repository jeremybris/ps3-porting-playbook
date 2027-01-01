// The first page of the setup: one folder is chosen, and it shows what of the game is in it. The texts and the rules of it, without the window (shared/ui/native_setup.h draws) and without the installing (app.cpp).
#pragma once
#include "finder.h"
#include "one_folder.h"
#include "../shared/ui/native_setup.h"
namespace tmx::ui {
namespace setup = rex::ui::setup;
setup::DiscCheck as_check(const Found&);
enum { kGame, kUpdate, kRpcs3, kSystem, kDrive, kLines };                              // the lines of the page, in the order in which they are kept (Choices::discs); shown in another one
void fill_page(setup::Options&, const fs::path& home, const fs::path& downloads);      // the lines, their checks, the search. home: the program's folder, looked through by itself; downloads: where "Get what is missing" puts what it brings
extern bool no_drive;                                                 // the player has taken RPCS3's hard disk out of its line: it is not chosen by itself again
extern bool update_decided;                                           // the line of the update is empty because the player has said so: RPCS3's hard disk does not fill it when the page opens
Key key_of(const setup::Choices&);
struct Lacks { bool update = false, rpcs3 = false, system = false; }; Lacks lacks(const setup::Choices&);      // what "Get what is missing" can bring
std::vector<setup::Step> get_steps(const Lacks&, bool update_too, const fs::path& folder); void take_what_came(setup::Choices&, const fs::path& folder);
bool updates(const setup::Choices&);                                  // the game is made with its update: it needs one, or the player has given the right one
bool goes_with(const Found& update, const setup::Choices&); std::string together(const Found& update, const Decrypted&);          // why these do not go together, though each is right by itself; empty = they do
bool fill_choices(setup::Choices&, const fs::path& folder, const std::vector<fs::path>& beside, std::string& said, std::vector<std::string>& why);      // the same search without a window, for --prepare --folder: fills what is still empty. why: for each of the three what is wrong, empty where something was found
}
