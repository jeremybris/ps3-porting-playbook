[
    ('trophies', "if (t.grade != 'P' && t.event.empty()) v.push_back", "if (t.event.empty()) v.push_back", 'trophynames'),
    ('trophies', "if (t.grade != 'P' && t.event.empty()) v.push_back", "if (t.grade != 'P') v.push_back", 'trophynames'),
    ('trophies', "v.push_back({ id, t.name, t.detail,", "v.push_back({ id, t.said[menus::language()].first, t.detail,", 'trophynames'),
    ('trophies', "t.grade == 'G' ? 50 : t.grade == 'S' ? 20 : 10 }); channel::list(v);", "10 }); channel::list(v);", 'trophynames'),
    ('trophies', "changed++; tell_names(*s); const", "changed++; const", 'trophynames'),
]
