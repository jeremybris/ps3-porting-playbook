[
    ('loader', 'fs >= 16 ? (u32)ld32(g + va + 12) : ~0u', '(u32)ld32(g + va + 12)', 'loader'), ('loader', '(u32)ld32(g + va + 12) : ~0u', '(u32)ld32(g + va + 12) : 0', 'loader'), ('loader', 'o->tls_memory = ms;', 'o->tls_memory = fs;', 'loader'),
    ('loader', 'i->second + add', 'i->second', 'libvariables'), ('loader', 'for (bool gives : { true, false }) for (auto& [name, file] : libraries)', 'for (auto& [name, file] : libraries) for (bool gives : { true, false })', 'libvariables'), ('loader', 'given[{ lib, nid }] = at;', 'given[{ "libA", nid }] = at;', 'libvariables'),
]
