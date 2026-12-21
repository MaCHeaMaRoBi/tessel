/* Minimal __tls_get_addr for Orbis PRXs: the loader gives user PRXs no TLS block.
 * One static PRX has one PT_TLS block, so all offsets share one 16 KiB block per thread.
 *
 * Slots are looked up by Orbis kernel thread id. Thread exit is observed with an
 * Orbis pthread key destructor (libkernel API only: this PRX's private musl pthread
 * state is not initialized for JVM-created threads). A small generation token is
 * stored as the key value so a late destructor cannot reclaim a slot that was
 * reused by a newer thread. If the key cannot be created or set, the slot still
 * works for the thread's lifetime (it just is not recycled). */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <orbis/libkernel.h>

typedef struct {
    uint64_t module;
    uint64_t offset;
} tls_index;

#define TLS_MAX_THREADS 128
#define TLS_BLOCK_SIZE  16384
#define TLS_TOKEN_INDEX_MASK 0xffffu

typedef struct {
    int32_t tid;
    char *block;
} tls_slot;

static tls_slot slots[TLS_MAX_THREADS];
static char blocks[TLS_MAX_THREADS][TLS_BLOCK_SIZE];
static char fallback[TLS_BLOCK_SIZE];
static uint32_t slot_generation[TLS_MAX_THREADS];
static volatile int lock;
static OrbisPthreadKey tls_key;
static int tls_key_state; /* 0 = uninitialized, 2 = creating, 1 = ready, -1 = failed */

static void tls_lock(void) {
    while (__atomic_test_and_set(&lock, __ATOMIC_ACQUIRE)) {}
}

static void tls_unlock(void) {
    __atomic_clear(&lock, __ATOMIC_RELEASE);
}

static void tls_slot_release(void *token) {
    uintptr_t value = (uintptr_t)token;
    uint32_t index = (uint32_t)(value & TLS_TOKEN_INDEX_MASK);
    uint32_t generation = (uint32_t)((value >> 16) & 0xffffu);
    if (index == 0 || index > TLS_MAX_THREADS) return;
    int slot = (int)index - 1;
    tls_lock();
    if (slots[slot].block != NULL && slot_generation[slot] == generation) {
        slots[slot].block = NULL;
        slots[slot].tid = 0;
    }
    tls_unlock();
}

static void tls_key_ensure(void) {
    int state = __atomic_load_n(&tls_key_state, __ATOMIC_ACQUIRE);
    if (state == 1 || state == -1) return;
    int expected = 0;
    if (__atomic_compare_exchange_n(&tls_key_state, &expected, 2, 0,
                                    __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        OrbisPthreadKey key = 0;
        int32_t rc = scePthreadKeyCreate(&key, tls_slot_release);
        if (rc == 0) {
            tls_key = key;
            __atomic_store_n(&tls_key_state, 1, __ATOMIC_RELEASE);
        } else {
            __atomic_store_n(&tls_key_state, -1, __ATOMIC_RELEASE);
        }
        return;
    }
    while (__atomic_load_n(&tls_key_state, __ATOMIC_ACQUIRE) == 2) {}
}

__attribute__((visibility("hidden"))) void *__tls_get_addr(tls_index *ti) {
    int32_t tid = scePthreadGetthreadid();
    char *block = NULL;
    tls_lock();
    for (int i = 0; i < TLS_MAX_THREADS; i++) {
        if (slots[i].block != NULL && slots[i].tid == tid) {
            block = slots[i].block;
            break;
        }
    }
    tls_unlock();
    if (!block) {
        tls_key_ensure();
        int key_ready = __atomic_load_n(&tls_key_state, __ATOMIC_ACQUIRE) == 1;
        uintptr_t token = 0;
        tls_lock();
        for (int i = 0; i < TLS_MAX_THREADS; i++) {
            if (slots[i].block != NULL && slots[i].tid == tid) {
                block = slots[i].block;
                break;
            }
        }
        if (!block) {
            for (int i = 0; i < TLS_MAX_THREADS; i++) {
                if (slots[i].block != NULL) continue;
                block = blocks[i];
                memset(block, 0, TLS_BLOCK_SIZE);
                slots[i].tid = tid;
                slots[i].block = block;
                if (key_ready) {
                    uint32_t generation = (slot_generation[i] + 1) & 0xffffu;
                    if (generation == 0) generation = 1;
                    slot_generation[i] = generation;
                    token = ((uintptr_t)generation << 16) | (uintptr_t)(i + 1);
                }
                break;
            }
        }
        tls_unlock();
        if (block && token) {
            /* If this fails the slot stays active for this thread's lifetime;
             * lookup by tid still works, but the slot cannot be recycled. */
            (void)scePthreadSetspecific(tls_key, (const void *)token);
        }
    }
    if (!block) block = fallback;
    size_t offset = (size_t)ti->offset;
    if (offset >= TLS_BLOCK_SIZE) offset = 0;
    return block + offset;
}
