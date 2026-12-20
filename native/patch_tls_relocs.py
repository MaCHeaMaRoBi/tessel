#!/usr/bin/env python3
"""Clear R_X86_64_DTPMOD64 relocations in a PRX ELF for orbis_tls.c.

The PS4 loader has no TLS block for user PRXs; our hidden __tls_get_addr ignores the module id,
so turn DTPMOD64 into R_X86_64_NONE rather than letting the loader resolve it.
"""
import struct
import sys

R_X86_64_NONE = 0
R_X86_64_DTPMOD64 = 16
SHT_RELA = 4
EM_X86_64 = 62


def patch(path):
    data = bytearray(open(path, "rb").read())
    e_shoff, = struct.unpack_from("<Q", data, 40)
    e_shentsize, e_shnum = struct.unpack_from("<HH", data, 58)
    count = 0
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        sh_type, = struct.unpack_from("<I", data, off + 4)
        if sh_type != SHT_RELA:
            continue
        sh_offset, sh_size = struct.unpack_from("<QQ", data, off + 24)
        sh_entsize, = struct.unpack_from("<Q", data, off + 56)
        assert sh_entsize == 24, (i, sh_entsize)
        for r in range(sh_offset, sh_offset + sh_size, 24):
            info, = struct.unpack_from("<Q", data, r + 8)
            if info & 0xffffffff == R_X86_64_DTPMOD64:
                struct.pack_into("<Q", data, r + 8, info & ~0xffffffff | R_X86_64_NONE)
                count += 1
    assert struct.unpack_from("<H", data, 18)[0] == EM_X86_64
    open(path, "wb").write(data)
    return count


if __name__ == "__main__":
    n = patch(sys.argv[1])
    print("patched DTPMOD64 relocs:", n)
