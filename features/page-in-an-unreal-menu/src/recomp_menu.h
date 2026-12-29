#pragma once
#include "rt.h"
namespace tmx::rt { void framerate_ready(); void recomp_menu_ready(); TM_FUNC(recomp_menu_tick); }      // tick: the game's main thread, before each of its pictures
