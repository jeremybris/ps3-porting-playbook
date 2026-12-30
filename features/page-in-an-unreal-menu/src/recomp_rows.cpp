// The rows of the page "Recomp": what each is called, what it may be, and what a press of left or right does. Each change goes to the kit's settings, works at once and is written into user/settings.ini (pc::keep).
// The page has room for nine rows. The defaults are the console's values and not what the kit thinks suits this PC
#include "recomp_rows.h"
#include "game.h"
#include "rt.h"
#include "../../launcher/src/pc_settings.h"                           // the kit's, found from its runtime/src
#include <vector>
namespace tmx::rt::recomp {
struct Choice { const char *value, *label; };
struct Row { const char *label, *key, *original; std::vector<Choice> choices; };
static const std::vector<Row>& table() {
    static const std::vector<Choice> off_on = { { "0", "Off" }, { "1", "On" } };
    static const std::vector<Row> all = {
        { "Resolution", "resolution", "1280x720", { { "1280x720", "1280 x 720" }, { "1920x1080", "1920 x 1080" }, { "2560x1440", "2560 x 1440" }, { "3840x2160", "3840 x 2160" } } },
        { "Internal Resolution", "supersampling", "1", { { "1", "100%" }, { "1.25", "125%" }, { "1.5", "150%" }, { "2", "200%" } } },
        { "Frame Rate", "frame_rate", "30", { { "30", "30 fps" }, { "60", "60 fps" }, { "90", "90 fps" }, { "120", "120 fps" } } },
        { "VSync", "vsync", "1", off_on },
        { "Fullscreen", "screen_mode", "0", off_on },
        { "Window Size", "window_size", "1280x720", { { "1280x720", "1280 x 720" }, { "1600x900", "1600 x 900" }, { "1920x1080", "1920 x 1080" }, { "2560x1440", "2560 x 1440" } } },
        { "Show Frame Rate", "overlay", "off", { { "off", "Off" }, { "basic", "On" }, { "advanced", "Advanced" } } },
        { "Vibration", "vibration", "100", { { "0", "Off" }, { "25", "25%" }, { "50", "50%" }, { "75", "75%" }, { "100", "100%" } } },
        { "Stick Deadzone", "deadzone", "0", { { "0", "Original" }, { "5", "5%" }, { "10", "10%" }, { "15", "15%" }, { "20", "20%" } } },
    };
    static const std::vector<Row> here = [] { std::vector<Row> v; pc::Row p; for (auto& r : all) if (pc::row(r.key, p)) v.push_back(r); else log("menu: this build has no setting %s, its row is left out", r.key); return v; }();
    return here;
}
static bool change(const Row& r, const char* to) {                    // false: not possible on this PC. The value can be in use although it was not written down
    if (!pc::set_value(r.key, to)) return false;
    log("menu: %s = %s%s", r.key, to, pc::keep(r.key, to) ? "" : ", but it could not be written down"); return true;
}
u32 count() { return (u32)table().size(); }
std::string label(u32 i) { return i < count() ? table()[i].label : ""; }
std::string value(u32 i) { if (i >= count()) return {}; const Row& r = table()[i]; const std::string v = pc::value(r.key); for (auto& x : r.choices) if (v == x.value) return x.label; return v == "display" ? "Display" : v; }
bool step(u32 i, int way) {
    if (i >= count()) return false; const Row& r = table()[i]; const int n = (int)r.choices.size(); int at = -1; const std::string v = pc::value(r.key);
    for (int k = 0; k < n; k++) if (v == r.choices[k].value) at = k; if (at < 0) at = way > 0 ? -1 : n;      // a value of the file that is none of the choices
    for (int k = 0; k < n - 1; k++) { at = (at + way + n) % n; if (change(r, r.choices[at].value)) return true; log("menu: %s cannot be %s here", r.key, r.choices[at].value); }      // the next one then
    return false;
}
void defaults() { log("menu: the original settings"); for (auto& r : table()) if (pc::value(r.key) != r.original) change(r, r.original); }
u32 changes() { return pc::changes(); }
}
