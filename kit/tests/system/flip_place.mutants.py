[
    ('gcm', 'if (ahead) ahead--; stands(); say_flipped(); }', 'if (ahead) ahead--; say_flipped(); }', 'flipplace'),
    ('gcm', 'get = to; stands(); say_flipped(); }', 'get = to; say_flipped(); }', 'flipplace'),
    ('gcm', 'return pass_by == ~0u && last - rd', 'return last - rd', 'readerthrough'),
    ('gcm', 'if (get == pass_by.load(std::memory_order_relaxed)) pass_by = ~0u;', '', 'readerthrough'),
]
