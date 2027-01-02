[
    ('files', 'if (!to_write) { if (out == original) instead(guest, out); if (game.file) game.file(guest, out); }', '{ if (!to_write && out == original) instead(guest, out); if (game.file) game.file(guest, out); }', 'gamefile'),
    ('files', 'if (!write && game.pieces) f->pieces', 'if (game.pieces) f->pieces', 'gamepieces'),
    ('files', 'if (to - at > done) done = to - at, more = true;', '', 'gamepieces'),
    ('files', 'if (from >= to || from > at + done) continue;', 'if (from >= to) continue;', 'gamepieces'),
    ('sync', 'bool job = !A64(2) && game.waits_for_job', 'bool job = game.waits_for_job', 'gamejobs'),
    ('sync', 'if (game.job_left_behind(c, m)) {', 'if (false) {', 'gamejobs'),
    ('rate', 'if (rt::game.code_hook && rt::game.code_hook(c, m, at)) return;', '', 'gamecode'),
]
