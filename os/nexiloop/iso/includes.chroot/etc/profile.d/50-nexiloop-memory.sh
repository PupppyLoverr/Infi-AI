# nexiloopOS: keep glibc arena count and trim threshold lean across desktop sessions.
export MALLOC_ARENA_MAX=2
export MALLOC_TRIM_THRESHOLD_=65536
export MALLOC_MMAP_THRESHOLD_=131072
export MALLOC_MMAP_MAX_=65536
export MESA_SHADER_CACHE_MAX_SIZE=64M
