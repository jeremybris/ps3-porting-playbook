// What the console is connected to: one 1280x720 screen at 59.94 Hz and stereo sound. The game draws in 720p; larger pictures are the renderer's business.
#include "rt.h"
#include "sound.h"
namespace tmx::rt {
static const u64 VIDEO_BAD = 0xFFFFFFFF8002B225ull, VIDEO_NO_DEVICE = 0xFFFFFFFF8002B224ull;   // CELL_VIDEO_OUT_ERROR_UNSUPPORTED_DISPLAY_MODE, ..._DEVICE_NOT_FOUND
static void put_mode(u8* p, u8 id) { p[0] = id; p[1] = 1; p[2] = 0; p[3] = 2; p[4] = p[5] = 0; st16(p + 6, 1); }   // progressive, no conversion, 16:9, 59.94 Hz
static u8 used_format, used_aspect = 2; static u32 used_pitch = 1280 * 4;
LIB(cellVideoOutGetNumberOfDevice) { return A(0) == 0 ? 1 : A(0) == 1 ? 0 : VIDEO_BAD; }      // one display at the first output, none at the second
LIB(cellVideoOutGetDeviceInfo) {
    if (A(0) > 1) return VIDEO_BAD; if (A(0) == 1 || A(1)) return VIDEO_NO_DEVICE; u8* p = m + A(2); memset(p, 0, 12 + 20 + 32 * 8 + 32); p[1] = 1; st16(p + 2, 1000); p[4] = 1; p[5] = 1; p[6] = 1;   // HDMI, RGB, one mode, ready
    const u16 colour[8] = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF }; for (int i = 0; i < 8; i++) st16(p + 12 + i * 2, colour[i]); st32(p + 28, 100); put_mode(p + 32, 2); return OK;
}
LIB(cellVideoOutGetState) { if (A(0) == 1) return VIDEO_NO_DEVICE; u8* p = m + A(2); memset(p, 0, 16); p[1] = 1; put_mode(p + 8, 2); return OK; }
LIB(cellVideoOutGetResolution) {
    static const u16 k[][3] = { { 1, 1920, 1080 }, { 2, 1280, 720 }, { 4, 720, 480 }, { 5, 720, 576 }, { 10, 1600, 1080 }, { 11, 1440, 1080 }, { 12, 1280, 1080 }, { 13, 960, 1080 } };
    for (auto& r : k) if (r[0] == A(0)) { st16(m + A(1), r[1]); st16(m + A(1) + 2, r[2]); return OK; } return VIDEO_BAD;
}
LIB(cellVideoOutGetResolutionAvailability) { return A(0) == 0 && A(1) == 2 && (A(2) == 0 || A(2) == 2); }
LIB(cellVideoOutConfigure) { u8* p = m + A(1); if (A(0)) return VIDEO_NO_DEVICE; if (p[0] != 2) return VIDEO_BAD; used_format = p[1]; used_aspect = p[2]; used_pitch = (u32)ld32(p + 12); log("video: mode %u, format %u, aspect %u, pitch %u", p[0], used_format, used_aspect, used_pitch); return OK; }
LIB(cellVideoOutGetScreenSize) { return VIDEO_BAD; }                  // the size in centimetres is only known for 3D television sets
// The sound outputs: one, the main one (0), with stereo sound that is not packed. { kind, number of modes, state, 3 bytes, latency (16 bits), 16 modes of { coding, channels, rates, -, layout (32 bits) } }; rates 4: 48 kHz. The modes begin at byte 8: read in a game that takes its sound for "off" when it finds no channels there
static void put_sound_mode(u8* p) { p[0] = 0; p[1] = 2; p[2] = 4; p[3] = 0; st32(p + 4, 1); }
LIB(cellAudioOutSetCopyControl) { if (A(0)) return 0xFFFFFFFF8002B242ull; return OK; }      // (output, 0 free to 2 never): nothing here is recorded
LIB(cellAudioOutGetNumberOfDevice) { return A(0) == 0 ? 1 : 0; }
LIB(cellAudioOutGetDeviceInfo) { if (A(0) > 1) return 0xFFFFFFFF8002B242ull; if (A(0) == 1 || A(1)) return 0xFFFFFFFF8002B244ull; u8* p = m + A(2); memset(p, 0, 8 + 16 * 8); p[1] = 1; p[2] = 1; st16(p + 6, 1000); put_sound_mode(p + 8); return OK; }
LIB(cellAudioOutGetState) { if (A(0) > 1) return 0xFFFFFFFF8002B242ull; if (A(0) == 1 || A(1)) return 0xFFFFFFFF8002B244ull; u8* p = m + A(2); memset(p, 0, 20); put_sound_mode(p + 12); return OK; }      // { state 0 = on, coding, 6 bytes, mix-down (32 bits), mode }
static u8 used_channels = 8, used_coding;
LIB(cellAudioOutGetConfiguration) { if (A(0)) return 0xFFFFFFFF8002B244ull; u8* p = m + A(1); memset(p, 0, 16); p[0] = used_channels; p[1] = used_coding; st32(p + 12, sound_down); return OK; }      // { channels, coding, 10 bytes, mix-down (32 bits) }
LIB(cellAudioOutGetSoundAvailability) { return A(0) == 0 && A(1) == 0 ? 2 : 0; }  // linear PCM, two channels
LIB(cellAudioOutGetSoundAvailability2) { return A(0) == 0 && A(1) == 0 && A(2) == 4 && A(3) == 2 ? 2 : 0; }      // (output, coding, rates, channels, -): the one mode that the list has
// Two channels without mix-down: the console plays the first two and nothing else. The surround mixer that the games use for their films puts the whole stereo mix there and once more on 4 and 5, in one game 4.6 ms later: added up here, voices
// sounded as if spoken through a tube. A recording of a PS3 has no trace of that second one
// With mix-down (1: to stereo, 2: to 5.1) the console adds the other channels to those it has, so all of them go on to the speakers there are. The field stands at byte 12. Read at byte 4 (reserved, always 0), every game was taken for one without mix-down,
// and one that puts the voices of its films on the centre channel alone had films without voices
LIB(cellAudioOutConfigure) {
    if (A(0)) return 0xFFFFFFFF8002B244ull; u8* p = m + A(1); const u32 down = (u32)ld32(p + 12); used_channels = p[0]; used_coding = p[1]; if (down <= 2) sound_down = down;      // other values leave it as it is
    sound_out = p[0] == 2 && !sound_down ? 2 : SOUND_CHANNELS; log("sound: %u channels, encoder %u, mix-down %X", p[0], p[1], down); return OK;
}
}
