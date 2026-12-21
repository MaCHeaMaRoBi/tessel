/* Link-only libffi stubs: Minecraft never calls Callback/libffi. */
#include <stddef.h>
#include <stdint.h>

#include "ffi.h"

#define FFI_TYPE(name, size, align, code) \
    ffi_type ffi_type_##name = { (size), (align), (code), NULL }

FFI_TYPE(void, 0, 1, FFI_TYPE_VOID);
FFI_TYPE(uint8, 1, 1, FFI_TYPE_UINT8);
FFI_TYPE(sint8, 1, 1, FFI_TYPE_SINT8);
FFI_TYPE(uint16, 2, 2, FFI_TYPE_UINT16);
FFI_TYPE(sint16, 2, 2, FFI_TYPE_SINT16);
FFI_TYPE(uint32, 4, 4, FFI_TYPE_UINT32);
FFI_TYPE(sint32, 4, 4, FFI_TYPE_SINT32);
FFI_TYPE(uint64, 8, 8, FFI_TYPE_UINT64);
FFI_TYPE(sint64, 8, 8, FFI_TYPE_SINT64);
FFI_TYPE(float, 4, 4, FFI_TYPE_FLOAT);
FFI_TYPE(double, 8, 8, FFI_TYPE_DOUBLE);
FFI_TYPE(longdouble, sizeof(long double), _Alignof(long double), FFI_TYPE_LONGDOUBLE);
FFI_TYPE(pointer, 8, 8, FFI_TYPE_POINTER);

const char *ffi_get_version(void) { return "3.5.2-stub"; }
unsigned long ffi_get_version_number(void) { return 0x030502ul; }
unsigned int ffi_get_default_abi(void) { return FFI_DEFAULT_ABI; }
size_t ffi_get_closure_size(void) { return 0; }

ffi_status ffi_prep_cif(ffi_cif *cif, ffi_abi abi, unsigned int nargs,
                        ffi_type *rtype, ffi_type **atypes) {
    (void)cif; (void)abi; (void)nargs; (void)rtype; (void)atypes;
    return FFI_BAD_ABI;
}

ffi_status ffi_prep_cif_var(ffi_cif *cif, ffi_abi abi, unsigned int nfixedargs,
                            unsigned int ntotalargs, ffi_type *rtype, ffi_type **atypes) {
    (void)cif; (void)abi; (void)nfixedargs; (void)ntotalargs; (void)rtype; (void)atypes;
    return FFI_BAD_ABI;
}

void ffi_call(ffi_cif *cif, void (*fn)(void), void *rvalue, void **avalue) {
    (void)cif; (void)fn; (void)rvalue; (void)avalue;
}

ffi_call_plan *ffi_call_plan_alloc(ffi_cif *cif) { (void)cif; return NULL; }
void ffi_call_plan_invoke(ffi_call_plan *plan, void (*fn)(void), void *rvalue, void **avalue) {
    (void)plan; (void)fn; (void)rvalue; (void)avalue;
}
void ffi_call_plan_free(ffi_call_plan *plan) { (void)plan; }
size_t ffi_call_plan_size(ffi_call_plan *plan) { (void)plan; return 0; }

ffi_status ffi_get_struct_offsets(ffi_abi abi, ffi_type *struct_type, size_t *offsets) {
    (void)abi; (void)struct_type; (void)offsets;
    return FFI_BAD_ABI;
}

void *ffi_closure_alloc(size_t size, void **code) {
    (void)size;
    if (code) *code = NULL;
    return NULL;
}
void ffi_closure_free(void *writable) { (void)writable; }
ffi_status ffi_prep_closure_loc(ffi_closure *closure, ffi_cif *cif,
                                void (*fun)(ffi_cif *, void *, void **, void *),
                                void *user_data, void *codeloc) {
    (void)closure; (void)cif; (void)fun; (void)user_data; (void)codeloc;
    return FFI_BAD_ABI;
}
