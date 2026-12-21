/* Orbis executable-memory allocator for dyncall callbacks (legacy LWJGL 3.2.2).
 *
 * dyncall's POSIX backend uses mmap()+mprotect() to create RW->RX callback thunks.
 * On PS4 a normal anon mapping cannot be executed; executable pages must come from
 * direct memory mapped with sceKernelMapNamedDirectMemory() and promoted with
 * sceKernelMprotect(), the same sequence as orbis-compat's JIT arena. */
#include <orbis/libkernel.h>
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/types.h>

#include "tessel_diag.h"

#define WX_GRANULE 0x4000u
#define WX_MAX_SLOTS 128
#define WX_LOG_PATH "/data/tessel/jit.log"

typedef struct {
    void *addr;
    size_t size;
    off_t phys;
} WxSlot;
static WxSlot g_slots[WX_MAX_SLOTS];
static volatile int g_lock;

static void wx_log(const char *fmt, ...) {
    if (!tessel_diag_verbose_enabled()) return;
    char b[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n > (int)sizeof b) n = (int)sizeof b;
    int fd = sceKernelOpen(WX_LOG_PATH, 0x1 | 0x8 | 0x200, 0644);
    if (fd >= 0) {
        sceKernelWrite(fd, b, (size_t)n);
        sceKernelClose(fd);
    }
}

int dcAllocWX(size_t size, void **pp) {
    if (!pp) return -1;
    size_t len = (size + WX_GRANULE - 1u) & ~(WX_GRANULE - 1u);
    if (len == 0) len = WX_GRANULE;

    off_t phys = 0;
    int32_t rc = sceKernelAllocateDirectMemory(0, (off_t)sceKernelGetDirectMemorySize(),
                                               len, WX_GRANULE, ORBIS_KERNEL_WB_ONION, &phys);
    if (rc < 0) {
        wx_log("[jit] AllocateDirectMemory(%llu) failed 0x%08x\n",
               (unsigned long long)len, (unsigned)rc);
        return -1;
    }
    void *p = NULL;
    rc = sceKernelMapNamedDirectMemory(&p, len, ORBIS_KERNEL_PROT_CPU_RW, 0, phys,
                                       WX_GRANULE, "lwjgl_cb");
    if (rc < 0 || !p) {
        wx_log("[jit] MapNamedDirectMemory(%llu) failed 0x%08x p=%p\n",
               (unsigned long long)len, (unsigned)rc, p);
        if (rc == 0 && p) sceKernelMunmap(p, len);
        sceKernelReleaseDirectMemory(phys, len);
        return -1;
    }
    rc = sceKernelMprotect(p, len, ORBIS_KERNEL_PROT_CPU_RW | ORBIS_KERNEL_PROT_CPU_EXEC);
    if (rc < 0) {
        wx_log("[jit] Mprotect RXW at %p len %llu failed 0x%08x\n",
               p, (unsigned long long)len, (unsigned)rc);
        sceKernelMunmap(p, len);
        sceKernelReleaseDirectMemory(phys, len);
        return -1;
    }

    while (__atomic_test_and_set(&g_lock, __ATOMIC_ACQUIRE)) {}
    int slot = -1;
    for (int i = 0; i < WX_MAX_SLOTS; i++) {
        if (g_slots[i].addr == NULL) { slot = i; break; }
    }
    if (slot >= 0) {
        g_slots[slot].addr = p;
        g_slots[slot].size = len;
        g_slots[slot].phys = phys;
    }
    __atomic_clear(&g_lock, __ATOMIC_RELEASE);
    wx_log("[jit] callback alloc %llu at %p (slot %d)\n",
           (unsigned long long)len, p, slot);
    *pp = p;
    return 0;
}

int dcInitExecWX(void *p, size_t size) {
    (void)p; (void)size;
    return 0;
}

void dcFreeWX(void *p, size_t size) {
    (void)size;
    while (__atomic_test_and_set(&g_lock, __ATOMIC_ACQUIRE)) {}
    size_t len = 0;
    off_t phys = 0;
    int found = 0;
    for (int i = 0; i < WX_MAX_SLOTS; i++) {
        if (g_slots[i].addr == p) {
            len = g_slots[i].size;
            phys = g_slots[i].phys;
            g_slots[i].addr = NULL;
            g_slots[i].size = 0;
            g_slots[i].phys = 0;
            found = 1;
            break;
        }
    }
    __atomic_clear(&g_lock, __ATOMIC_RELEASE);
    if (!found) return;
    sceKernelMunmap(p, len);
    sceKernelReleaseDirectMemory(phys, len);
    wx_log("[jit] callback free %llu at %p\n", (unsigned long long)len, p);
}

void tessel_cb_trace(const char *what) {
    wx_log("[cb] %s\n", what ? what : "?");
}
