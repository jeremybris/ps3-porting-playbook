[
    ('gcm', 'told ? 1000000 / told : signal_period', 'signal_period', 'signals'),
    ('gcm', '!rate_by_signal ? 16683 : told', 'told', 'signals'),
    ('gcm', 'signal_period(rate, own_rate)', '1000000 / std::max(1u, rate)', 'signals'),
    ('gcm', 'signal_period(rate, own_rate)', '(rate > 60 ? 1000000 / rate : 16683)', 'signals'),
    ('gcm', 'signal_period(rate, own_rate)', 'signal_period(rate, 30)', 'signals'),
    ('gcm', 'signal_step(rate_now(), told)', 'signal_step(rate_now(), 0)', 'signals_live'),
    ('gcm', 'rate_by_signal && told && late', 'rate_by_signal && late', 'signals'),
    ('gcm', 'rate_by_signal && told && late', 'told && late', 'signals'),
    ('gcm', 'told && late < 50000', 'told', 'signals'),
]
