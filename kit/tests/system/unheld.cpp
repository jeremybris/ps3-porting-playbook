// Above the console's rate each picture is held back to it, but not where the game says so (GameFunctions::unheld), and afterwards again
#include "test.h"
#include "game.h"
#include "rate.h"
static bool loads; static double pictures(int n) { const u64 t = micros(); for (int i = 0; i < n; i++) rate_wait(); return (double)(micros() - t) / 1000; }
static void unheld(Ppu&) {
    const u32 was = rate_now(); game.unheld = [] { return loads; }; rate_set(100); pictures(1);
    CHECK(pictures(20) > 180); loads = true; CHECK(pictures(20) < 20); loads = false; pictures(1); CHECK(pictures(20) > 180);      // 10 ms each; none
    game.unheld = nullptr; CHECK(pictures(20) > 180); rate_set(was);
}
static Test t1("unheld", unheld);
