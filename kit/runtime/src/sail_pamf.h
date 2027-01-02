// PAMF films for cellSail: MPEG-2 pictures (mpeg2.cpp) and up to two tracks of ATRAC3plus, taken out of the program stream here. The sound is decoded by FFmpeg.
// FFmpeg (avcodec-63.dll, avutil-61.dll and what they need) is not part of the port: it is looked for in TMX_FFMPEG, else in the folder "ffmpeg" beside the program. Without it a PAMF film is silent, and the log says so.
#pragma once
#include <deque>
#include <vector>
namespace tmx::rt::sail {
struct Ffmpeg {
    bool there = false; HMODULE codec = nullptr, util = nullptr;
    void* (*find)(const char*); void* (*context)(void*); int (*open)(void*, void*, void*); void (*close)(void**); void* (*packet)(); void (*packet_free)(void**); int (*packet_room)(void*, int); void (*packet_empty)(void*); int (*send)(void*, void*); int (*receive)(void*, void*); void (*flush)(void*);
    void* (*frame)(); void (*frame_free)(void**); int (*option)(void*, const char*, const char*, int); void* (*parameters)(); void (*parameters_free)(void**); int (*from_context)(void*, void*); int (*to_context)(void*, void*);
    static const Ffmpeg& get() {
        static Ffmpeg f; static std::once_flag once; std::call_once(once, [] {
            std::wstring at(32768, 0); if (const wchar_t* e = _wgetenv(L"TMX_FFMPEG")) { at.resize(GetFullPathNameW(e, (DWORD)at.size(), at.data(), nullptr)); } else { at.resize(GetModuleFileNameW(nullptr, at.data(), (DWORD)at.size())); at.resize(at.find_last_of(L'\\')); at += L"\\ffmpeg"; }
            auto load = [&](const wchar_t* n) { return LoadLibraryExW((at + L"\\" + n).c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32); }; f.util = load(L"avutil-61.dll"); f.codec = load(L"avcodec-63.dll"); if (!f.util || !f.codec) { log("film: FFmpeg (avcodec-63.dll, avutil-61.dll) is not in %ls: PAMF films are silent", at.c_str()); return; }
            bool ok = true; auto one = [&](HMODULE h, auto& to, const char* n) { to = (std::remove_reference_t<decltype(to)>)(void*)GetProcAddress(h, n); ok &= to != nullptr; };
            one(f.codec, f.find, "avcodec_find_decoder_by_name"); one(f.codec, f.context, "avcodec_alloc_context3"); one(f.codec, f.open, "avcodec_open2"); one(f.codec, f.close, "avcodec_free_context"); one(f.codec, f.packet, "av_packet_alloc"); one(f.codec, f.packet_free, "av_packet_free"); one(f.codec, f.packet_room, "av_new_packet"); one(f.codec, f.packet_empty, "av_packet_unref"); one(f.codec, f.send, "avcodec_send_packet"); one(f.codec, f.receive, "avcodec_receive_frame"); one(f.codec, f.flush, "avcodec_flush_buffers");
            one(f.util, f.frame, "av_frame_alloc"); one(f.util, f.frame_free, "av_frame_free"); one(f.util, f.option, "av_opt_set"); one(f.codec, f.parameters, "avcodec_parameters_alloc"); one(f.codec, f.parameters_free, "avcodec_parameters_free"); one(f.codec, f.from_context, "avcodec_parameters_from_context"); one(f.codec, f.to_context, "avcodec_parameters_to_context");
            unsigned (*v)(), (*w)(); one(f.codec, v, "avcodec_version"); one(f.util, w, "avutil_version"); f.there = ok && v() >> 16 == 63 && w() >> 16 == 61; if (!f.there) log("film: this FFmpeg has another interface than the one that is known here (63, 61): PAMF films are silent"); });
        return f;
    }
};
struct AvDecoder {                                                    // the places inside FFmpeg's structures are those of its versions 63 and 61, which get() has made sure of
    const Ffmpeg& f = Ffmpeg::get(); void *x = nullptr, *p = nullptr, *o = nullptr; ~AvDecoder() { close(); } AvDecoder() = default; AvDecoder(const AvDecoder&) = delete;
    void close() { if (x) f.close(&x); if (p) f.packet_free(&p); if (o) f.frame_free(&o); x = p = o = nullptr; }
    bool open(const char* name, int block) {                           // block: bytes of one unit of sound, 0: pictures
        close(); if (!f.there) return false; void* c = f.find(name); if (!c || !(x = f.context(c))) return false; p = f.packet(); o = f.frame();
        if (block) { if (f.option(x, "ar", "48000", 0) || f.option(x, "ch_layout", "stereo", 0)) return false; void* q = f.parameters(); f.from_context(q, x); int* i = (int*)q; const bool known = i[33] == 2 && i[38] == 48000; if (known) i[39] = block; const bool ok = known && f.to_context(x, q) >= 0; f.parameters_free(&q); if (!ok) { log("film: FFmpeg's parameters for sound lie elsewhere"); return false; } }
        else f.option(x, "threads", "2", 0);
        return !f.open(x, c, nullptr);
    }
    template <class Got> bool feed(const u8* d, u32 n, Got got) {      // n 0: the end, everything that is still inside comes out. false: damaged
        bool ok; if (n) { if (f.packet_room(p, (int)n)) return false; memcpy(((u8**)p)[3], d, n); ok = !f.send(x, p); f.packet_empty(p); } else ok = !f.send(x, nullptr);
        while (!f.receive(x, o)) got((u8* const*)o, (const int*)o + 16, (const int*)o + 26); return ok;      // planes, bytes a line, { width, height, samples, form }
    }
    void flush() { if (x) f.flush(x); }
};
// Takes a program stream apart, 2048 bytes at a time
struct Split {
    std::vector<u8> pictures, sound[2]; std::deque<std::vector<u8>> units, blocks[2]; size_t looked = 0; bool begun = false;
    void clear() { pictures.clear(); units.clear(); for (int i = 0; i < 2; i++) sound[i].clear(), blocks[i].clear(); looked = 0; begun = false; }
    bool pack(const u8* p, u32 n) {                                    // false: no pack
        if (n < 14 || p[0] || p[1] || p[2] != 1 || p[3] != 0xBA) return false; u32 at = 14 + (p[13] & 7);
        while (at + 9 <= n && !p[at] && !p[at + 1] && p[at + 2] == 1) {
            const u32 id = p[at + 3], l = (u32)p[at + 4] << 8 | p[at + 5]; if (at + 6 + l > n) return false; const u8 *q = p + at + 6, *e = q + l; at += 6 + l; if ((id != 0xE0 && id != 0xBD) || l < 3) continue; q += 3 + q[2]; if (q > e) return false;
            if (id == 0xE0) pictures.insert(pictures.end(), q, e); else if (e - q >= 4 && q[0] < 2) sound[q[0]].insert(sound[q[0]].end(), q + 4, e);
        }
        cut(false); return true;
    }
    void cut(bool end) {                                               // whole pictures: a new one begins at a sequence, a group or a picture that follows a picture
        size_t i = looked; const size_t have = pictures.size(); size_t from = 0; bool inside = begun;
        for (; i + 4 <= have; i++) { if (pictures[i] || pictures[i + 1] || pictures[i + 2] != 1) continue; const u8 k = pictures[i + 3]; if (k != 0xB3 && k != 0xB8 && k != 0) continue; if (inside) { units.emplace_back(pictures.begin() + (ptrdiff_t)from, pictures.begin() + (ptrdiff_t)i); from = i; inside = false; } if (!k) inside = true; i += 3; }
        if (end) { if (inside && have > from) units.emplace_back(pictures.begin() + (ptrdiff_t)from, pictures.end()); pictures.clear(); looked = 0; begun = false; } else { pictures.erase(pictures.begin(), pictures.begin() + (ptrdiff_t)from); looked = std::min(i, have) - from; begun = inside; }
        for (int t = 0; t < 2; t++) { auto& s = sound[t]; size_t at = 0; while (at + 8 <= s.size()) { if (s[at] != 0x0F || s[at + 1] != 0xD0) { at++; continue; } const size_t n = (((size_t)(s[at + 2] & 3) << 8 | s[at + 3]) + 1) * 8; if (at + 8 + n > s.size()) break; blocks[t].emplace_back(s.begin() + (ptrdiff_t)at + 8, s.begin() + (ptrdiff_t)(at + 8 + n)); at += 8 + n; } s.erase(s.begin(), s.begin() + (ptrdiff_t)at); }
    }
};
}
