# mistakes for the scene with floats (scene_tone) and its last draw: file, original, mistake, tests that should notice one of them. None of them touches memory or the order of work on the card
[
 ('shaders.cpp', 'into_light(s) && !strncmp(m.c, "xyz", 3)', 'into_light(s) && !false', 'tone'),
 ('shaders.cpp', 'saturate && scene_tone && !general', 'false && !general', 'tone'),
 ('shaders.cpp', 'into_light(s) && !strncmp', '!strncmp', 'tone'),
 ('shaders.cpp', ', 0.0, 65504.0)"); else if', ', 0.0, 2.0)"); else if', 'tone'),
 ('pipes.cpp', '(scene_tone && curve_of(s) >> 16)', 'false', 'tone general'),
 ('light_scene.inc', 'scene_marked || scene_tone || scene_place', 'scene_marked || scene_place', 'tone'),
 ('light_scene.inc', 'if (!lit_scene.on || lit_scene.done || b.colours != 1', 'if (!lit_scene.on || b.colours != 1', 'tone'),
 ('light_scene.inc', 'x->format == VK_FORMAT_R16G16B16A16_SFLOAT && x->w == 1280', 'x->w == 1280', 'tone'),
 ('light_scene.inc', 'lit_scene.now = &lit_scene.single; light_finish(); }\n', 'lit_scene.now = &lit_scene.single; }\n', 'tone'),
 ('rsx.cpp', 'if (s(0x310) & 1 || (s(0x324) & 0x10101) != 0x10101) return; bool due', 'bool due', 'tone'),
 ('rsx.cpp', 's.reg[0x1FEC >> 2] = curve | 0x10000;', '', 'tone'),
 ('rsx.cpp', 's.reg[0x1FEC >> 2] = curve; c.bound = was;', 'c.bound = was;', 'tone'),
 ('rsx.cpp', 'c.values_old = c.new_pictures = true; c.unit_bound = 0; c.dirty |= TARGETS | STATE | FRAGMENT;', 'c.values_old = c.new_pictures = true; c.unit_bound = 0; c.dirty |= TARGETS | STATE;', 'tone'),
 ('rsx.cpp', 'due = light_tone_due(c.bound', 'due = !light_tone_due(c.bound', 'tone'),
 ('light_scene.inc', 'if (!lit_scene.on || lit_scene.done || b.colours != 1 || b.width != 1280 || b.height != 720 || !b.colour[0] || !eight_bits(*static_cast<Surface*>(b.colour[0])))', 'if (!lit_scene.on || lit_scene.done || b.colours != 1 || b.width != 1280 || b.height != 720 || !b.colour[0])', 'tone'),
]
