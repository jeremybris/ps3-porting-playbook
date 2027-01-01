[
    ('threads', 'const u64 left = (due - now) * time_slow(); if (left > early + 400) { sleep_roughly(left - early); continue; }', 'const u64 left = (due - now) * time_slow(); if (left > 400) { sleep_roughly(left); continue; }', 'picturesexact'),
    ('threads', 'const u64 left = (due - now) * time_slow(); if (left > early + 400) { sleep_roughly(left - early); continue; }', 'const u64 left = (due - now) * time_slow();', 'picturesexact'),
    ('gcm', 'SetThreadPriority(GetCurrentThread(), exact ? THREAD_PRIORITY_ABOVE_NORMAL : THREAD_PRIORITY_NORMAL);', '', 'signalexact'),
    ('gcm', 'if (exact) return sleep_to(next, 600);', '', 'signalexact'),
    ('gcm', 'many && step >= 2000', 'many', 'signalexact'),
    ('rate', 'if (at > now) sleep_to((u64)(at * 1e6), early());', '', 'holdexact'),
    ('threads', '(line_held = held_up, true)', 'true', 'lineheld'),
    ('threads', 'round < 300)', 'round < 20)', 'linebusy'),
    ('pipes', 'const u32 cores = processors(); return', 'const u32 cores = std::max(2u, std::thread::hardware_concurrency()); return', 'pipeworkers'),
]
