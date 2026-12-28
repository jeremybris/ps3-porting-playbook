[
    ('gcm', 'if (ahead) ahead--; gpu::memory_doubt(); }', 'if (ahead) ahead--; }', 'doubt'),
    ('gcm', 'if (ahead) ahead--; gpu::memory_doubt(); }', 'gpu::memory_doubt(); }', 'doubt'),
    ('gcm', 'if (ahead) ahead--; else if (!own) { const bool gate', 'if (!own) { const bool gate', 'doubt'),
    ('gcm', 'if (gate && (ahead || !gate_ahead)) gpu::chip_gate(chip);', '', 'doubt'),
    ('gcm', 'if (gate && (ahead || !gate_ahead)) gpu::chip_gate(chip);', 'gpu::chip_gate(chip);', 'doubt'),
    ('gcm', 'if (gate && (ahead || !gate_ahead)) gpu::chip_gate(chip);', 'if (gate) gpu::chip_gate(chip);', 'doubt'),
    ('gcm', 'if (to == at) { gate_ahead = true; break; } at = to; }', 'if (to == at) to += 4; at = to; }', 'doubt'),
    ('gcm', 'back = at + 4; at = h & 0xFFFFFFFC; } else if ((h & 0xFFFF0003)', 'at += 4; } else if ((h & 0xFFFF0003)', 'doubt'),
    ('gcm', 'if (!back) break; at = back; back = 0; }', 'break; }', 'doubt'),
    ('gcm', 'for (; at != put && n < 1u << 18; n++) {', 'for (; at != rd(control) + 0x40 && n < 1u << 18; n++) {', 'doubt'),
]
