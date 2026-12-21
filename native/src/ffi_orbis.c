/* libffi platform glue for Orbis: executable closure arena + Windows/EFI64 stubs. */
#include <stddef.h>
#include <stdint.h>

#include <orbis/libkernel.h>
#include <ffi.h>
#include <ffi_common.h>
#include <tramp.h>

#define FFI_GRANULE      0x4000u
#define FFI_ARENA_BYTES  0x10000u
#define FFI_PROT_RW      0x03
#define FFI_PROT_RWX     0x07
#define FFI_CLOSURE_ALIGN 16u

typedef struct ffi_closure_hdr {
    size_t total;
    struct ffi_closure_hdr *next;
} ffi_closure_hdr;

static uint8_t *closure_arena;
static size_t closure_used;
static ffi_closure_hdr *closure_free_list;
static volatile int closure_lock;

static void closure_lock_acquire(void) {
    while (__atomic_test_and_set(&closure_lock, __ATOMIC_ACQUIRE)) {}
}
static void closure_lock_release(void) {
    __atomic_clear(&closure_lock, __ATOMIC_RELEASE);
}

static int ensure_closure_arena_locked(void) {
    if (closure_arena) return 1;
    size_t len = FFI_ARENA_BYTES;
    off_t phys = 0;
    void *got = NULL;
    if (sceKernelAllocateDirectMemory(0, (off_t)sceKernelGetDirectMemorySize(), len,
                                      FFI_GRANULE, ORBIS_KERNEL_WB_ONION, &phys) != 0)
        return 0;
    if (sceKernelMapNamedDirectMemory(&got, len, FFI_PROT_RW, 0, phys, FFI_GRANULE,
                                      "lwjgl_ffi") != 0 || !got) {
        sceKernelReleaseDirectMemory(phys, len);
        return 0;
    }
    if (sceKernelMprotect(got, len, FFI_PROT_RWX) != 0) {
        sceKernelMunmap(got, len);
        sceKernelReleaseDirectMemory(phys, len);
        return 0;
    }
    closure_arena = (uint8_t *)got;
    closure_used = 0;
    closure_free_list = NULL;
    return 1;
}

void *ffi_closure_alloc(size_t size, void **code) {
    if (code) *code = NULL;
    if (!code || size > FFI_ARENA_BYTES - (FFI_CLOSURE_ALIGN - 1u))
        return NULL;
    size_t aligned = (size + (FFI_CLOSURE_ALIGN - 1u)) & ~(size_t)(FFI_CLOSURE_ALIGN - 1u);
    if (aligned > FFI_ARENA_BYTES - sizeof(ffi_closure_hdr))
        return NULL;
    size_t total = aligned + sizeof(ffi_closure_hdr);

    closure_lock_acquire();
    if (!ensure_closure_arena_locked()) {
        closure_lock_release();
        return NULL;
    }

    ffi_closure_hdr *hdr = NULL;
    ffi_closure_hdr *prev = NULL;
    for (ffi_closure_hdr *cur = closure_free_list; cur; prev = cur, cur = cur->next) {
        if (cur->total >= total) {
            if (prev) prev->next = cur->next;
            else closure_free_list = cur->next;
            size_t remain = cur->total - total;
            if (remain >= sizeof(ffi_closure_hdr) + FFI_CLOSURE_ALIGN) {
                ffi_closure_hdr *tail = (ffi_closure_hdr *)((uint8_t *)cur + total);
                tail->total = remain;
                tail->next = closure_free_list;
                closure_free_list = tail;
                cur->total = total;
            }
            hdr = cur;
            break;
        }
    }
    if (!hdr) {
        if (total > FFI_ARENA_BYTES - closure_used) {
            closure_lock_release();
            return NULL;
        }
        hdr = (ffi_closure_hdr *)(closure_arena + closure_used);
        closure_used += total;
        hdr->total = total;
    }
    hdr->next = NULL;
    void *p = (uint8_t *)hdr + sizeof(ffi_closure_hdr);
    closure_lock_release();
    *code = p;
    return p;
}

void ffi_closure_free(void *ptr) {
    if (!ptr) return;
    ffi_closure_hdr *hdr = (ffi_closure_hdr *)((uint8_t *)ptr - sizeof(ffi_closure_hdr));
    closure_lock_acquire();
    uintptr_t base = (uintptr_t)closure_arena;
    uintptr_t addr = (uintptr_t)ptr;
    if (closure_arena && addr >= base + sizeof(ffi_closure_hdr) &&
        addr < base + FFI_ARENA_BYTES) {
        hdr->next = closure_free_list;
        closure_free_list = hdr;
    }
    closure_lock_release();
}

void *ffi_data_to_code_pointer(void *data) { return data; }

int ffi_tramp_is_present(void *closure) { (void)closure; return 0; }

int ffi_tramp_is_supported(void) { return 0; }
void *ffi_tramp_alloc(int flags) { (void)flags; return NULL; }
void ffi_tramp_set_parms(void *tramp, void *data, void *code) {
    (void)tramp; (void)data; (void)code;
}
void *ffi_tramp_get_addr(void *tramp) { (void)tramp; return NULL; }
void ffi_tramp_free(void *tramp) { (void)tramp; }

/* ffi64.c links the EFI64 paths because FFI_EFI64 aliases FFI_WIN64 in this ABI enum.
 * Minecraft only uses FFI_UNIX64, so these never run. */
ffi_status ffi_prep_cif_machdep_efi64(ffi_cif *cif) {
    (void)cif;
    return FFI_BAD_ABI;
}
void ffi_call_efi64(ffi_cif *cif, void (*fn)(void), void *rvalue, void **avalue) {
    (void)cif; (void)fn; (void)rvalue; (void)avalue;
}
void ffi_call_go_efi64(ffi_cif *cif, void (*fn)(void), void *rvalue, void **avalue,
                       void *closure) {
    (void)cif; (void)fn; (void)rvalue; (void)avalue; (void)closure;
}
ffi_status ffi_prep_closure_loc_efi64(ffi_closure *closure, ffi_cif *cif,
                                      void (*fun)(ffi_cif *, void *, void **, void *),
                                      void *user_data, void *codeloc) {
    (void)closure; (void)cif; (void)fun; (void)user_data; (void)codeloc;
    return FFI_BAD_ABI;
}
ffi_status ffi_prep_go_closure_efi64(ffi_go_closure *closure, ffi_cif *cif,
                                     void (*fun)(ffi_cif *, void *, void **, void *)) {
    (void)closure; (void)cif; (void)fun;
    return FFI_BAD_ABI;
}
