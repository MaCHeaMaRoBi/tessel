/* Minimal __tls_get_addr for Orbis PRXs: the loader gives user PRXs no TLS block.
 * One static PRX has one PT_TLS block, so all offsets share one 16 KiB block per thread. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <orbis/libkernel.h>

typedef struct {
    uint64_t module;
    uint64_t offset;
} tls_index;

#define TLS_MAX_THREADS 64
#define TLS_BLOCK_SIZE  16384

typedef struct {
    int32_t tid;
    char *block;
} tls_slot;

static tls_slot slots[TLS_MAX_THREADS];
static char blocks[TLS_MAX_THREADS][TLS_BLOCK_SIZE];
static char fallback[TLS_BLOCK_SIZE];
static volatile int lock;
static int slot_count;

__attribute__((visibility("hidden"))) void *__tls_get_addr(tls_index *ti) {
    int32_t tid = scePthreadGetthreadid();
    while (__atomic_test_and_set(&lock, __ATOMIC_ACQUIRE)) {}
    char *block = NULL;
    for (int i = 0; i < slot_count; i++) {
        if (slots[i].tid == tid) {
            block = slots[i].block;
            break;
        }
    }
    if (!block && slot_count < TLS_MAX_THREADS) {
        block = blocks[slot_count];
        memset(block, 0, TLS_BLOCK_SIZE);
        slots[slot_count].tid = tid;
        slots[slot_count].block = block;
        slot_count++;
    }
    __atomic_clear(&lock, __ATOMIC_RELEASE);
    if (!block) block = fallback;
    return block + (ti->offset < TLS_BLOCK_SIZE ? ti->offset : 0);
}
