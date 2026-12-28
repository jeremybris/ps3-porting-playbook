// Calls of a game made for system software 1.93: a keyboard's keys thrown away, a disc that is changed
#include "test.h"
static void early_calls(Ppu& c) {
    CHECK(L(cellKbClearBuf, 0) == 0xFFFFFFFF80121004ull); CHECK(!L(cellKbInit, 1)); CHECK(L(cellKbClearBuf, 0) == 0xFFFFFFFF80121007ull); CHECK(L(cellKbClearBuf, 127) == 0xFFFFFFFF80121002ull); CHECK(!L(cellKbEnd));
    CHECK(!L(cellDiscGameRegisterDiscChangeCallback, 0, 0)); CHECK(!L(cellDiscGameUnregisterDiscChangeCallback));
}
static Test t1("earlycalls", early_calls);
