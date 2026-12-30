// Part of surfaces.cpp, for a game that makes its whole picture in 8 bits and works out itself how light becomes the display's code, in a program whose result is cut off at white by the picture it goes to (scene_wide: the size of its scene). For HDR (hdr.h).
// While HDR is there, every picture of that size and every one of the screen's size, 1280x720, has a twin with floats, in which light may be brighter than white. What the game draws into the picture goes into the twin, and what it draws there while it looks at another
// such picture looks at that one's twin. So the light comes through the game's own steps to the window, signs and menus are laid over it by the game's own blending, and hdr_show.frag brings it into the range of the display.
// Everybody else sees the game's own picture, which gets the twin's first, cut off at white (wide_read): memory, copies, and all draws into other pictures, for instance those that measure how bright the scene is or make the glow. So the game decides everything as it does without HDR.
// A program that cuts off at white itself has to be named (wide_open: fragment_code; shaders.cpp leaves its upper ends open then). Without HDR nothing of this happens.
static bool wide_moving; static u32 wide_told;                          // wide_on (surfaces.cpp) only changes between two pictures (wide_picture); hdr::active can change in the middle of one
static Wide* wide_of(const Image* own) { for (Wide* w : wides) if (w->of == own) return w; return nullptr; }
static Surface* wide_own(Surface* s) { Wide* w = wides.empty() ? nullptr : wide_twin(s); return w ? w->of : s; }
static void wide_copy(Surface& a, Surface& b) { wide_moving = true; light_copy(a, b); wide_moving = false; }
static void wide_read(const Image& own) { if (wides.empty() || wide_moving) return; if (Wide* w = wide_of(&own); w && w->ahead) { w->ahead = false; wide_copy(w->twin, *w->of); } }      // before anybody looks at the game's own picture
static void wide_over(const Image& own) { if (wides.empty() || wide_moving) return; if (Wide* w = wide_of(&own)) { wide_read(own); w->behind = true; now_stamp = 0; } }      // before somebody else writes into it, a part perhaps
static void wide_gone(const Surface* s) { for (size_t i = 0; i < wides.size(); i++) if (Wide* w = wides[i]; w->of == s) { if (w->twin.image) retire(w->twin, w->twin.kept); wides.erase(wides.begin() + (ptrdiff_t)i); delete w; return; } }
static bool wide_size(const Bound& b, u32 across, u32 down) { if (scene_wide[0] == ~0u) return true; /* tests: every picture */ return down == 1 && ((b.width == scene_wide[0] && b.height == scene_wide[1]) || (across == 1 && b.width == 1280 && b.height == 720)); }
static Image* wide_begin(Surface& s, bool anew) {                      // the game draws into s: into what really, null: into s. anew: the whole of s is cleared right after
    Wide* w = wide_of(&s); if (!w) wides.push_back(w = new Wide{ &s }); if (!light_image(w->twin, s, s.width, s.height)) { wide_gone(&s); return nullptr; }
    if (w->behind && !anew) wide_copy(s, w->twin); w->behind = false; w->twin.bound = bind_count; return &w->twin;
}
static void wide_drawn(const Image* i) { if (Wide* w = wides.empty() ? nullptr : wide_twin(i)) w->ahead = true; }
static Surface* wide_look(const Surface& own) { Wide* w = wides.empty() ? nullptr : wide_of(&own); return w && !w->behind ? &w->twin : nullptr; }      // for one who can use the light
static void wide_picture() {                                           // a picture is over: HDR may have come or gone
    const bool on = scene_wide[0] && hdr::active; if (on == wide_on) return; wide_on = on; if (!on) { for (Wide* w : wides) wide_read(*w->of); while (!wides.empty()) wide_gone(wides.back()->of); }
    now_stamp = 0; bind_count++; stamp++; state_count++; if (wide_told++ < 20) log(on ? "graphics: the game's pictures keep their light above white (HDR)" : "graphics: the game's pictures end at white again");
}
