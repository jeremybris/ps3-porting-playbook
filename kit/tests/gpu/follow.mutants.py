# mistakes for a scene that is handed on (scene_follow): file, original, mistake, tests that should notice one of them. None of them touches memory or the order of work on the card
[
 ('rsx.cpp', '    c.unit_bound |= used; for (u32 m = used; m; m &= m - 1) c.unit_components', '    for (u32 m = used; m; m &= m - 1) c.unit_components', 'follow'),
 ('rsx.cpp', 'curve | 0x30000;', 'curve | 0x10000;', 'follow'),
 ('rsx.cpp', 's.reg[0x1FEC >> 2] = curve; c.bound = was; c.what = what; follow_done', 'c.bound = was; c.what = what; follow_done', 'follow'),
 ('rsx.cpp', 'if (follow_due(c.bound, v, k))', 'if (false && follow_due(c.bound, v, k))', 'follow'),
 ('shaders.cpp', '(i.w[1 + k] & 3) == 2 ? "above_white(" + x + ")" : x;', 'x;', 'follow'),
 ('pipes.cpp', 'curve_of(s) >> 17', 'false', 'follow general'),
 ('surfaces.cpp', 'if (any) { follow_old(&s); ', 'if (any) { ', 'follow'),
 ('light_scene.inc', 'if (t->of == s) t->right = false; }', 'if (t->of == s) t->right = true; }', 'follow'),
 ('light_scene.inc', 'if (!there) light_copy(d, follows_twin->light); return true;', 'return true;', 'follow'),
 ('light_scene.inc', 'on_screen(b)) { if (hdr_tracks(d)) return false; }', 'on_screen(b)) { return false; }', 'follow'),
 ('hdr_window.h', 'p.nits[1] = hdr::menus_white();', 'p.nits[1] = hdr::wish.menus;', 'follow'),
]
