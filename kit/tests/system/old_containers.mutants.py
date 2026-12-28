[('core', 'SYS(342, memory_container_destroy_old) { return sys_memory_container_destroy(c, m); }', 'SYS(342, memory_container_destroy_old) { return OK; }', 'oldcontainers'), ('core', 'SYS(341, memory_container_create_old) { return sys_memory_container_create(c, m); }', 'SYS(341, memory_container_create_old) { st32(m + A(0), 5); return OK; }', 'oldcontainers'),
 ('core', 'st32(m + A(0) + 4, b.size - b.at); return OK;', 'st32(m + A(0) + 4, b.size); return OK;', 'oldcontainers'),
 ('core', 'if (!there) return ESRCH_; st32(m + A(0), b.size);', 'st32(m + A(0), b.size);', 'oldcontainers')]
