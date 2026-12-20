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

static uint8_t *closure_arena;
static size_t closure_used;

/* shortcut: closures are bumped from one RWX arena and never reclaimed; MC creates only a
 * handful of callbacks, so an allocator with free-list reuse is not needed yet. */
void *ffi_closure_alloc(size_t size, void **code) {
    size_t aligned = (size + 7u) & ~(size_t)7u;
    if (!code || aligned > FFI_ARENA_BYTES)
        return NULL;
    if (!closure_arena) {
        size_t len = FFI_ARENA_BYTES;
        off_t phys = 0;
        void *got = NULL;
        if (sceKernelAllocateDirectMemory(0, (off_t)sceKernelGetDirectMemorySize(), len,
                                          FFI_GRANULE, ORBIS_KERNEL_WB_ONION, &phys) != 0)
            return NULL;
        if (sceKernelMapNamedDirectMemory(&got, len, FFI_PROT_RW, 0, phys, FFI_GRANULE,
                                          "lwjgl_ffi") != 0 || !got) {
            sceKernelReleaseDirectMemory(phys, len);
            return NULL;
        }
        if (sceKernelMprotect(got, len, FFI_PROT_RWX) != 0) {
            sceKernelMunmap(got, len);
            sceKernelReleaseDirectMemory(phys, len);
            return NULL;
        }
        closure_arena = (uint8_t *)got;
    }
    if (closure_used + aligned > FFI_ARENA_BYTES)
        return NULL;
    void *p = closure_arena + closure_used;
    closure_used += aligned;
    *code = p;
    return p;
}

void ffi_closure_free(void *ptr) { (void)ptr; }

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
