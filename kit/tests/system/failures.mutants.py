[
    ('core', 'if (getenv("TMX_PLACES")) for', 'if (false) for', 'failures'), ('core', 'at >= 0x10000 && readable(at, 256)', 'at >= 0x10000', 'failures'),
    ('failure', 'if (walking) return EXCEPTION_CONTINUE_SEARCH; auto&', 'auto&', 'failures'),
    ('failure', 'if (!ReadProcessMemory(GetCurrentProcess(), (void*)c.Rsp, &c.Rip, 8, &n)) return false; c.Rsp += 8; return true;', 'return false;', 'failures'),
    ('failure', 'if (m == GetModuleHandleW(nullptr)) {', 'if (true) {', 'failures'),
    ('failure', 'ask(t, 9, &from, sizeof from, nullptr);', '{}', 'failures'),
    ('failure', 'over = *e->ContextRecord;', '', 'failures'),
    ('failure', 'if (is == at) break; if (is) continue;', 'if (is) continue;', 'invalidnumbers'), ('failure', 'void invalid_watch() { if (invalid_on())', 'void invalid_watch() { if (false)', 'invalidnumbers'), ('failure', 'set(c.MxCsr & ~0x81u); return', 'return', 'invalidnumbers'),
    ('threads', 'e ? t - strtoull(e, nullptr, 10) * 79800000 : 0', 't - t', 'pconfor'),
    ('core', 'finish(3, last.c_str());', 'finish(3, "stopped");', 'failures'),
]
