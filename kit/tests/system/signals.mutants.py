[
    ('gcm', 'told ? told : rate > 60 ? rate : 0; return n', 'rate > 60 ? rate : 0; return n', 'signals'),
    ('gcm', 'const u32 n = !rate_by_signal ? 0 : told', 'const u32 n = told', 'signals'),
    ('gcm', 'told ? told : rate > 60 ? rate : 0; return n', 'told ? told : rate; return n', 'signals'),
    ('gcm', 'signal_step(rate_now(), signals_a_second)', 'signal_step(rate_now(), 0)', 'signals_live'),
]
