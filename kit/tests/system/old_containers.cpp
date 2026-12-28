// Memory containers by their older numbers, 341 and 342
#include "test.h"
static void containers(Ppu& c) {
    u32 p = mem(16), s = mem(16); auto left = [&] { CHECK(!S(352, s)); return rd(s + 4); }; u32 before = left();
    CHECK(!S(341, p, 0x300000)); u32 id = rd(p); CHECK(id && id != ~0u); CHECK(left() == before - 0x300000); const u32 size = mem(16); st32(g + size + 8, 0xEEEEEEEE); CHECK(!S(343, size, id)); CHECK(rd(size) == 0x300000 && rd(size + 4) == 0x300000 && rd(size + 8) == 0xEEEEEEEE); CHECK(S(343, size, id + 1000) == ESRCH_); CHECK(!S(350, 0x100000, id, 0x400, p)); u32 at = rd(p); CHECK(at && readable(at, 0x100000)); CHECK(!S(343, size, id)); CHECK(rd(size) == 0x300000 && rd(size + 4) == 0x200000); CHECK(S(342, id) == EBUSY_); CHECK(!S(349, at)); CHECK(!S(342, id)); CHECK(S(342, id) == ESRCH_); CHECK(left() == before);
    CHECK(S(341, p, 0xFFFFF) == ENOMEM_); CHECK(!S(341, p, 0x100000)); id = rd(p); CHECK(!S(325, id)); CHECK(left() == before);        // both numbers mean the same things
}
static Test t1("oldcontainers", containers);
