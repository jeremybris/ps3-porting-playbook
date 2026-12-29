// Blocks without an address, out of the memory that a container has set aside
#include "test.h"
static void blocks(Ppu& c) {
    u32 p = mem(16), s = mem(16); auto left = [&] { CHECK(!S(352, s)); return rd(s + 4); }; auto in_it = [&](u32 id) { CHECK(!S(343, s, id)); return rd(s + 4); }; const u32 before = left();
    CHECK(!S(324, p, 0x300000)); const u32 box = rd(p); CHECK(left() == before - 0x300000);
    CHECK(!L(sys_mmapper_allocate_memory_from_container, 0x200000, box, 0x400, p)); const u32 id = rd(p); CHECK(left() == before - 0x300000 && in_it(box) == 0x100000);      // the console's memory is not charged twice
    CHECK(L(sys_mmapper_allocate_memory_from_container, 0x200000, box, 0x400, p) == ENOMEM_ && rd(p) == id); CHECK(L(sys_mmapper_allocate_memory_from_container, 0x100000, box + 1000, 0x400, p) == ESRCH_); CHECK(L(sys_mmapper_allocate_memory_from_container, 0x10000, box, 0x400, p) == EALIGN_);
    CHECK(!L(sys_mmapper_allocate_memory_from_container, 0x10000, box, 0x200, p)); CHECK(!L(sys_mmapper_free_memory, rd(p))); CHECK(in_it(box) == 0x100000);
    CHECK(!S(330, 0x10000000, 0x40A, 0, p)); const u32 base = rd(p); CHECK(!L(sys_mmapper_map_memory, base, id, 0x40000)); st32(g + base + 0x1FFFFC, 0x12345678); CHECK(rd(base + 0x1FFFFC) == 0x12345678);
    CHECK(S(325, box) == EBUSY_); CHECK(L(sys_mmapper_free_memory, id) == EBUSY_); CHECK(!L(sys_mmapper_unmap_memory, base, p)); CHECK(!L(sys_mmapper_free_memory, id)); CHECK(in_it(box) == 0x300000 && left() == before - 0x300000); CHECK(!S(325, box)); CHECK(left() == before); CHECK(!S(331, base));
}
static Test t1("containerblocks", blocks);
