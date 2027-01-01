// Windows' XInput, the backup for SDL (input_devices.cpp): only when SDL does not start, or sees no controller at all for a while although XInput has one. It knows Xbox controllers and what pretends to be one, four at most, without light, motion or the motors in the triggers.
// Written from Microsoft's documentation of XInput. Only the thread of the devices uses it.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cstdint>
namespace tmx::input {
struct XPad { uint32_t packet; uint16_t buttons; uint8_t trigger[2]; int16_t lx, ly, rx, ry; };      // XINPUT_STATE
struct XMotors { uint16_t low, high; };                                // XINPUT_VIBRATION
struct XBattery { uint8_t type, level; };                              // XINPUT_BATTERY_INFORMATION
struct XInput { DWORD (WINAPI* get)(DWORD, XPad*) = nullptr; DWORD (WINAPI* set)(DWORD, XMotors*) = nullptr; DWORD (WINAPI* battery)(DWORD, BYTE, XBattery*) = nullptr; const char* name = ""; };      // battery may be missing: xinput9_1_0 has none
constexpr int XPADS = 4; constexpr uint32_t XPAD_ID = 0x58490000;      // the ids of these controllers: far from SDL's, which count from 1

inline XInput xinput_of_windows() {  // from the system's own folder only. Never given back: it has threads of its own
#ifdef _WIN32
    static const struct { const wchar_t* file; const char* name; } kFiles[] = { { L"xinput1_4.dll", "xinput1_4" }, { L"xinput1_3.dll", "xinput1_3" }, { L"xinput9_1_0.dll", "xinput9_1_0" } };
    for (auto& f : kFiles) if (HMODULE m = LoadLibraryExW(f.file, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        XInput x; x.get = (decltype(x.get))(void*)GetProcAddress(m, "XInputGetState"); x.set = (decltype(x.set))(void*)GetProcAddress(m, "XInputSetState"); x.battery = (decltype(x.battery))(void*)GetProcAddress(m, "XInputGetBatteryInformation"); x.name = f.name; if (x.get && x.set) return x;
    }
#endif
    return {};
}
inline void xinput_values(const XPad& s, uint8_t* button, int* trigger, int16_t* axis) {  // in SDL's order: 15 buttons, two triggers 0..255, left x, left y, right x, right y with down as plus
    static const uint16_t kBits[15] = { 0x1000, 0x2000, 0x4000, 0x8000, 0x0020, 0, 0x0010, 0x0040, 0x0080, 0x0100, 0x0200, 0x0001, 0x0002, 0x0004, 0x0008 };      // the sixth is the Guide button, which XInput keeps for itself
    for (int i = 0; i < 15; i++) button[i] = s.buttons & kBits[i] ? 255 : 0; for (int i = 0; i < 2; i++) trigger[i] = s.trigger[i];
    auto down = [](int y) { return (int16_t)-std::max(y, -32767); }; axis[0] = s.lx; axis[1] = down(s.ly); axis[2] = s.rx; axis[3] = down(s.ry);
}
inline int xinput_percent(const XBattery& b) { static const uint8_t kLevel[4] = { 5, 30, 65, 100 }; return (b.type == 2 || b.type == 3) && b.level < 4 ? kLevel[b.level] : -1; }      // 2, 3: runs on batteries. It knows four steps

// For tests (input_devices.cpp): where XInput comes from, whether SDL starts, and how long it may see nothing before XInput is asked, in seconds
extern XInput (*xinput_opens)(); extern bool (*sdl_starts)(); extern double xinput_waits;
}
