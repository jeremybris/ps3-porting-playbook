"""The card of a trophy (runtime/src/trophy_card.h) in a game with a look of its own, and in one without: python tests/trophies/card_test.py        a few seconds, no game and no window
A canvas that only writes down what is drawn. With colours given: these and the cup's, none of the kit's sheet metal, one straight edge. Without: as it always was."""
import subprocess, sys, tempfile
from pathlib import Path
K = Path(__file__).resolve().parents[2]; sys.path.insert(0, str(K / 'tools')); import where
CODE = r'''
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <set>
#include <string>
#include "trophy_card.h"
using namespace tmx::rt::trophies; static int bad; static void right(bool ok, const char* what) { if (!ok) { bad++; printf("WRONG: %s\n", what); } }
struct Canvas { std::set<uint32_t> colours; int edges = 0, boxes = 0; uint32_t cup = 0;
    void box(RECT r, uint32_t c, int) { colours.insert(c); boxes++; edges += c == cup && r.left == 0; } template <class... A> void text(RECT, const std::wstring&, int, int, uint32_t c, A...) { colours.insert(c); }
    int width(const std::wstring&, int, int) { return 50; } int height(const std::wstring&, int, int, int) { return 10; } template <class... A> void blend(A&&...) {} };
int main() {
    Card k{}; k.colour = 0xFFABCDEF; const RECT r{ 0, 0, 452, 112 }; const uint32_t kit[] = { 0xFF4A3C34, 0xFF171211, 0xFF54260E };
    Canvas own; own.cup = k.colour; draw_card(own, k, L"a", L"b", L"c", r, 1.0f, 1u, 2u, 3u, 4u, false); for (uint32_t c : kit) right(!own.colours.count(c), "a colour of the kit's sheet metal in a game with its own look"); right(own.colours.count(3) && own.colours.count(4) && own.colours.count(1) && own.colours.count(2), "the given colours"); right(own.edges == 1, "one straight edge in the colour of the cup");
    Canvas old; old.cup = k.colour; draw_card(old, k, L"a", L"b", L"c", r, 1.0f, 1u, 2u); for (uint32_t c : kit) right(old.colours.count(c), "without a look: as before"); right(old.edges > 10, "without a look: the torn edge");
    Canvas side; draw_beside(side, k, L"a", L"b", r, 1.0f, 1u, 4u); right(!side.colours.count(0xFF171211) && side.colours.count(4), "the picture beside the page"); printf(bad ? "trophy card: %d wrong\n" : "trophy card: all right\n", bad); return bad != 0; }
'''
with tempfile.TemporaryDirectory() as t:
    t = Path(t); (t / 'card.cpp').write_text(CODE, 'utf8'); r = subprocess.run([str(where.CLANG_CL), '-nologo', '-std:c++20', '-EHsc', '-D_CRT_SECURE_NO_WARNINGS', '-w', f'-I{K / "runtime/src"}', f'-I{K / "runtime/include"}', str(t / 'card.cpp'), f'-Fe{t / "card.exe"}', f'-Fo{t}/', '-link', 'user32.lib', 'gdi32.lib', '-force:unresolved'], capture_output=True, text=True, cwd=t)
    if not (t / 'card.exe').exists(): sys.exit(r.stdout + r.stderr)
    r = subprocess.run([str(t / 'card.exe')], capture_output=True, text=True); print(r.stdout, end=''); sys.exit(r.returncode)
