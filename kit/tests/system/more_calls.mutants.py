[('outputs', 'A(2) == 4 && A(3) == 2 ? 2 : 0', 'A(2) == 4 ? 2 : 0', 'morecalls'),
 ('pads', 'memset(m + A(0) + 12 + 16 * PORTS, 0, 8 * PORTS);', '', 'morecalls'),
 ('dialogs', 'i->second.ends = micros() + us;', 'i->second.ends = micros();', 'morecalls'),
 ('spu_threads', 'return !elf_segments(m, A(0), A(1), A(2), k)', 'return !elf_segments(m, A(0), A(1), ~0u, k)', 'morecalls'),
 ('spu_threads', 'if (ms > fs) add(2, va + fs, ms - fs, 0); } }\n    return true;', '} }\n    return true;', 'morecalls'),
 ('np', 'MANAGER(sceNpManagerGetOnlineId, !A(0), if (signed_in()) { memset(m + A(0), 0, 20); memcpy(m + A(0), net_player().data(), net_player().size()); return OK; } return NP_OFFLINE)', 'MANAGER(sceNpManagerGetOnlineId, !A(0), if (signed_in()) { memset(m + A(0), 0, 20); memcpy(m + A(0), net_player().data(), net_player().size()); return OK; } return OK)', 'offlinecalls')]
