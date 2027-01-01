# mistakes for the numbers of the commands and the images that rest (surfaces.cpp), noticed without a card: file, original, mistake, tests that should notice one of them
[
 ('surfaces.cpp', '{ statistics.slot_waits++; wait_for(s.number); }', 'wait_for(s.number);', 'gone 8'),
 ('surfaces.cpp', '&& s.number > last_done()) { statistics.slot_waits++;', ') { statistics.slot_waits++;', 'gone 11'),
 ('surfaces.cpp', ' && is_done(i->second.front().number)) {', ') {', 'gone 10'),
 ('surfaces.cpp', 'if (last_used + 3 <= frame)', 'if (last_used + 2 <= frame)', 'gone 10'),
 ('surfaces.cpp', 'if (last_used + 3 <= frame) { t.layout', 'if (false) { t.layout', 'gone 10'),
 ('surfaces.cpp', 'i->second.pop_front(); t.layout = VK_IMAGE_LAYOUT_UNDEFINED; t.stage = 0;', 'i->second.pop_front(); t.layout = VK_IMAGE_LAYOUT_UNDEFINED;', 'gone 10'),
 ('surfaces.cpp', 'textures_moved++; rested_bytes += k.piece.size;', 'rested_bytes += k.piece.size;', 'gone 10'),
 ('surfaces.cpp', ' || rested_bytes > texture_limit / 16)', ')', 'gone 10'),
 ('surfaces.cpp', 'q.front().number < old->front().number', 'q.front().number > old->front().number', 'gone 10'),
 ('surfaces.cpp', 'i->second.front().since < older_than', 'false', 'gone 10'),
 ('surfaces.cpp', 'image_for(t, false)', 'image_for(t)', 'gone 10'),
 ('surfaces.cpp', 'if (texture_bytes <= texture_limit) return;', 'if (texture_bytes + rested_bytes <= texture_limit) return;', 'gone 10'),
 ('surfaces.cpp', 'texture_limit * 3 / 4); drop_rested(~0ull); }', 'texture_limit * 3 / 4); }', 'gone 10'),
]
