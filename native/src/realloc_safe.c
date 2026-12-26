/*
 * Workaround for the OpenOrbis musl realloc bug on mmap-backed chunks.
 *
 * musl's realloc() tries mremap() for mmap-backed allocations and, when
 * mremap() fails (the Orbis libc provides an ENOSYS stub), falls back to
 * malloc() + memcpy() + free().  In this libc the fallback copies the old
 * usable size instead of min(old, new), so shrinking a large mmap chunk
 * writes far past the new allocation and corrupts the heap.
 *
 * Mesa's NIR serializer grows a blob to 256 KiB and then trims it to ~128 KiB
 * with realloc(); that shrink triggers the overflow.  Route chunks at/above
 * the mmap threshold through a malloc + bounded memcpy + free path and leave
 * smaller heap chunks on musl's normal in-place realloc path.
 */
#include <stddef.h>
#include <stdint.h>

extern void *malloc(size_t size);
extern void free(void *ptr);
extern size_t malloc_usable_size(void *ptr);
extern void *__real_realloc(void *ptr, size_t size);

/* Below this size, allocations stay in musl's brk heap (mmap threshold is
 * around 224 KiB); use them only if they cannot be mmap chunks. */
#define SAFE_REALLOC_MMAP_CUTOFF (192u * 1024u)

void *__wrap_realloc(void *ptr, size_t size)
{
    if (ptr == NULL)
        return malloc(size);
    if (size == 0) {
        free(ptr);
        return NULL;
    }

    size_t old = malloc_usable_size(ptr);
    if (old < SAFE_REALLOC_MMAP_CUTOFF)
        return __real_realloc(ptr, size);

    void *next = malloc(size);
    if (next == NULL)
        return NULL;

    size_t copy = old < size ? old : size;
    uint8_t *dst = (uint8_t *)next;
    const uint8_t *src = (const uint8_t *)ptr;
    for (size_t i = 0; i < copy; i++)
        dst[i] = src[i];

    free(ptr);
    return next;
}
