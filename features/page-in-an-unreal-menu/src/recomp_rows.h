// The rows of the page "Recomp" in the game's Options (src/recomp_menu.cpp shows them)
#pragma once
#include <tmx/ppu.h>
#include <string>
namespace tmx::rt::recomp { u32 count(); std::string label(u32 row); std::string value(u32 row); bool step(u32 row, int way); void defaults(); u32 changes(); }
