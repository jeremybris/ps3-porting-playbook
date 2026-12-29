// For test runs only: TMX_KEYS="2:W/1.5,5:mouse=400=0/1,8:Esc,11:away,14:back,20:unplug,25:plug,30:wheel=-1" = seconds : key by its name in settings.ini / seconds held (0.1). mouse=RIGHT=DOWN: that many counts, spread over the time held.
// pad=N/0.2: button N of the pretended controller (SDL's numbers: 0 cross, 6 start, 12 down). away, back: another window comes to the front, and ours again. unplug, plug: a pretended controller that was used goes, another one comes. TMX_KEYS=@FILE: lines are read as they are added, seconds from then, so that a script can follow the log.
// The keys take the same way as real ones, from the input layer on, and the window counts as in front. Not together with TMX_PRESS: that keeps a controller of its own
#include "input.h"
#include "pads.h"
#include "pause_self.h"
#include "rt.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
namespace tmx::rt {
struct Act { double at, held; int code, dx, dy; char what; int done = 0; }; static std::vector<Act> all;
static void more(const std::string& s, double from) {
    for (size_t a = 0, b; a < s.size(); a = b + 1) {
        b = std::min(s.find(',', a), s.size()); std::string x = s.substr(a, b - a); const size_t c = x.find(':'); if (c == x.npos) continue; Act k{ from + atof(x.c_str()), 0.1, 0, 0, 0, 'k' }; std::string n = x.substr(c + 1);
        if (const size_t h = n.find('/'); h != n.npos) { k.held = std::max(atof(n.c_str() + h + 1), 0.01); n.resize(h); }
        if (sscanf(n.c_str(), "mouse=%d=%d", &k.dx, &k.dy) == 2) k.what = 'm'; else if (sscanf(n.c_str(), "wheel=%d", &k.dx) == 1) k.what = 'w'; else if (sscanf(n.c_str(), "pad=%d", &k.dx) == 1) k.what = 'c'; else if (n == "away" || n == "back" || n == "unplug" || n == "plug") k.what = n == "plug" ? 'p' : n[0]; else if (!(k.code = input::key_code(n))) { log("TMX_KEYS: no key %s", n.c_str()); continue; }
        all.push_back(k);
    }
}
static DWORD WINAPI hands(void* text) {
    const std::string s = (const char*)text; const bool file = s[0] == '@'; size_t read = 0; if (!file) more(s, seconds());
    uint32_t pad = 0; log("TMX_KEYS: from now on");
    for (;; Sleep(4)) {
        input::host.in_front = [] { return true; }; pad_host.in_front = [] { return true; };      // again and again: the window and cellPadInit put their own there when they begin
        if (file) { std::ifstream f(s.substr(1), std::ios::binary); f.seekg((std::streamoff)read); std::string t((std::istreambuf_iterator<char>(f)), {}); if (const size_t e = t.rfind('\n'); f.is_open() && e != t.npos) { read += e + 1; t.resize(e); std::erase(t, '\r'); std::replace(t.begin(), t.end(), '\n', ','); more(t, seconds()); } }
        for (auto& k : all) {
            const double t = seconds() - k.at; if (t < 0 || k.done < 0) continue; const bool over = t >= k.held;
            if (k.what == 'k') { if (!k.done) k.done = 1, log("TMX_KEYS: %s", input::key_name(k.code).c_str()), input::feed_key(k.code, true); else if (over) input::feed_key(k.code, false), k.done = -1; }
            else if (k.what == 'm') { if (!k.done) log("TMX_KEYS: mouse %d %d", k.dx, k.dy); const int steps = (int)(std::min(t / k.held, 1.0) * 100); if (steps > k.done) input::feed_mouse(k.dx * steps / 100 - k.dx * k.done / 100, k.dy * steps / 100 - k.dy * k.done / 100), k.done = steps; if (over) k.done = -1; }
            else if (k.what == 'c') { if (!k.done || over) input::pretend_button(pad, input::PAD_CODE + k.dx, over ? 0 : 255), k.done = over ? -1 : 1; if (over) log("TMX_KEYS: button %d of the controller", k.dx); }
            else if (k.what == 'w') input::feed_wheel(k.dx), log("TMX_KEYS: wheel %d", k.dx), k.done = -1;
            else if (k.what == 'p') pad = input::pretend(input::XBOX_ONE), Sleep(300), input::pretend_button(pad, input::PAD_CODE + 7, 255), Sleep(80), input::pretend_button(pad, input::PAD_CODE + 7, 0), log("TMX_KEYS: plug %u", pad), k.done = -1;      // a press of the left stick, so that it was used
            else if (k.what == 'u') input::pretend_gone(pad), log("TMX_KEYS: unplug %u", pad), k.done = -1;
            else log("TMX_KEYS: %s", k.what == 'a' ? "away" : "back"), pause_self(PAUSE_BACKGROUND, k.what == 'a'), k.done = -1;
        }
    }
}
[[maybe_unused]] static const bool on = [] { if (const char* t = getenv("TMX_KEYS"); t && *t) if (HANDLE h = CreateThread(nullptr, 0, hands, (void*)t, 0, nullptr)) CloseHandle(h); return true; }();
}
