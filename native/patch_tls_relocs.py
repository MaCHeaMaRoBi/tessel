#!/usr/bin/env python3
"""Clear R_X86_64_DTPMOD64 relocations in a PRX ELF for orbis_tls.c.

The PS4 loader has no TLS block for user PRXs; our hidden __tls_get_addr ignores the module id,
so turn DTPMOD64 into R_X86_64_NONE rather than letting the loader resolve it.
"""
import os
import stat
import struct
import sys
import tempfile

R_X86_64_NONE = 0
R_X86_64_DTPMOD64 = 16
UNEXPECTED_TLS_RELOCS = {
    17: "R_X86_64_DTPOFF64",
    18: "R_X86_64_TPOFF64",
    19: "R_X86_64_TLSGD",
    20: "R_X86_64_TLSLD",
    21: "R_X86_64_DTPOFF32",
    22: "R_X86_64_GOTTPOFF",
    23: "R_X86_64_TPOFF32",
}
SHT_RELA = 4
EM_X86_64 = 62
ELFCLASS64 = 2
ELFDATA2LSB = 1


def write_atomic(path, data):
    target = os.path.abspath(path)
    directory = os.path.dirname(target) or "."
    mode = None
    try:
        mode = stat.S_IMODE(os.stat(target).st_mode)
    except OSError:
        pass
    fd, tmp = tempfile.mkstemp(prefix=".patch_tls_relocs.", dir=directory)
    try:
        with os.fdopen(fd, "wb") as f:
            fd = -1
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        if mode is not None:
            os.chmod(tmp, mode)
        os.replace(tmp, target)
    except BaseException:
        if fd >= 0:
            os.close(fd)
        try:
            os.unlink(tmp)
        except OSError:
            pass
        raise


def patch(path):
    with open(path, "rb") as f:
        data = bytearray(f.read())
    if len(data) < 64:
        raise ValueError("file too small to be an ELF64 header")
    if data[0:4] != b"\x7fELF":
        raise ValueError("bad ELF magic")
    if data[4] != ELFCLASS64:
        raise ValueError(f"not an ELF64 file (class {data[4]})")
    if data[5] != ELFDATA2LSB:
        raise ValueError("not a little-endian ELF file")
    e_machine, = struct.unpack_from("<H", data, 18)
    if e_machine != EM_X86_64:
        raise ValueError(f"unexpected ELF machine {e_machine} (expected {EM_X86_64})")

    e_shoff, = struct.unpack_from("<Q", data, 40)
    e_shentsize, e_shnum = struct.unpack_from("<HH", data, 58)
    if e_shoff == 0 or e_shnum == 0:
        raise ValueError("ELF has no section header table")
    if e_shentsize < 64:
        raise ValueError(f"invalid section header size {e_shentsize}")
    sh_table_end = e_shoff + e_shnum * e_shentsize
    if e_shoff > len(data) or sh_table_end > len(data):
        raise ValueError("section header table out of bounds")

    count = 0
    unexpected = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        sh_type, = struct.unpack_from("<I", data, off + 4)
        if sh_type != SHT_RELA:
            continue
        sh_offset, sh_size = struct.unpack_from("<QQ", data, off + 24)
        sh_entsize, = struct.unpack_from("<Q", data, off + 56)
        if sh_entsize != 24:
            raise ValueError(f"section {i}: unexpected RELA entry size {sh_entsize}")
        if sh_offset > len(data) or sh_size > len(data) - sh_offset:
            raise ValueError(f"section {i}: RELA table out of bounds")
        if sh_size % 24 != 0:
            raise ValueError(f"section {i}: RELA size {sh_size} is not a multiple of 24")
        for r in range(sh_offset, sh_offset + sh_size, 24):
            info, = struct.unpack_from("<Q", data, r + 8)
            rtype = info & 0xffffffff
            if rtype == R_X86_64_DTPMOD64:
                struct.pack_into("<Q", data, r + 8,
                                 (info & ~0xffffffff) | R_X86_64_NONE)
                count += 1
            elif rtype in UNEXPECTED_TLS_RELOCS:
                unexpected.append(UNEXPECTED_TLS_RELOCS[rtype])

    if unexpected:
        kinds = ", ".join(sorted(set(unexpected)))
        raise ValueError(
            f"unsupported TLS relocations remain (need explicit handling): {kinds}"
        )

    write_atomic(path, data)
    return count


def main(argv):
    if len(argv) != 2:
        print("usage: patch_tls_relocs.py <elf>", file=sys.stderr)
        return 2
    try:
        n = patch(argv[1])
    except (OSError, ValueError) as exc:
        print(f"patch_tls_relocs: {exc}", file=sys.stderr)
        return 1
    print("patched DTPMOD64 relocs:", n)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
