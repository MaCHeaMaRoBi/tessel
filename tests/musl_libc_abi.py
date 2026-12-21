#!/usr/bin/env python3
"""Verify the musl __libc layout assumption used by native/src/orbis_contract.c.

Checks the OpenOrbis toolchain's libc.a when present:
  * struct __libc symbol size is 0x70
  * __lock() tests the dword at __libc + 0x0c (threads_minus_1)

Skips cleanly when the toolchain (or binutils) is not available.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

EXPECTED_LIBC_SIZE = 0x70
EXPECTED_THREADS_MINUS_1_OFFSET = 0x0C


def find_libc():
    candidates = []
    env = os.environ.get("OO_PS4_TOOLCHAIN")
    if env:
        candidates.append(env)
    candidates.append(os.path.expanduser("~/ps4/OpenOrbis/PS4Toolchain"))
    for root in candidates:
        path = os.path.join(root, "lib", "libc.a")
        if os.path.isfile(path):
            return path
    return None


def main():
    libc = find_libc()
    if not libc:
        print("musl_libc_abi_test SKIP (toolchain libc.a not found)")
        return 0

    tools = {name: shutil.which(name) for name in ("ar", "nm", "objdump")}
    missing = [name for name, path in tools.items() if not path]
    if missing:
        print("musl_libc_abi_test SKIP (missing host tools: %s)" % ", ".join(missing))
        return 0

    nm_out = subprocess.check_output(
        [tools["nm"], "-S", "--defined-only", libc], text=True, stderr=subprocess.DEVNULL
    )
    libc_sizes = []
    for line in nm_out.splitlines():
        m = re.match(r"^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+\S\s+__libc$", line.strip())
        if m:
            libc_sizes.append(int(m.group(2), 16))
    if not libc_sizes:
        print("musl_libc_abi FAIL: __libc symbol not found in %s" % libc, file=sys.stderr)
        return 1
    if EXPECTED_LIBC_SIZE not in libc_sizes:
        print(
            "musl_libc_abi FAIL: __libc size %s != 0x%x in %s"
            % (", ".join("0x%x" % s for s in libc_sizes), EXPECTED_LIBC_SIZE, libc),
            file=sys.stderr,
        )
        return 1

    with tempfile.TemporaryDirectory(prefix="tessel_musl_abi_") as tmp:
        lock_obj = os.path.join(tmp, "__lock.lo")
        with open(lock_obj, "wb") as f:
            subprocess.check_call([tools["ar"], "p", libc, "__lock.lo"], stdout=f)
        disasm = subprocess.check_output(
            [tools["objdump"], "-dr", "-Mintel", lock_obj],
            text=True,
            stderr=subprocess.DEVNULL,
        )

    instr = None
    for line in disasm.splitlines():
        m = re.match(
            r"^\s*0:\s+([0-9a-fA-F ]+?)\s+cmp\s+DWORD PTR \[rip\+0x0\],0x0\b", line
        )
        if m:
            instr = m.group(1).split()
            break
    if not instr or len(instr) != 7 or instr[:2] != ["83", "3d"]:
        print("musl_libc_abi FAIL: unexpected __lock entry sequence", file=sys.stderr)
        print(disasm[:600], file=sys.stderr)
        return 1

    reloc = None
    for line in disasm.splitlines():
        m = re.match(
            r"^\s*([0-9a-fA-F]+):\s+R_X86_64_PC32\s+__libc\+0x([0-9a-fA-F]+)\s*$",
            line,
        )
        if m:
            reloc = (int(m.group(1), 16), int(m.group(2), 16))
            break
    if reloc is None:
        print("musl_libc_abi FAIL: __libc PC32 relocation missing from __lock", file=sys.stderr)
        return 1

    reloc_offset, addend = reloc
    # PC-relative RIP target = next instruction address + (S + addend - P).
    # With section-relative values: offset = addend + (instr_len - reloc_offset).
    target_offset = addend + (len(instr) - reloc_offset)
    if target_offset != EXPECTED_THREADS_MINUS_1_OFFSET:
        print(
            "musl_libc_abi FAIL: __lock accesses __libc+0x%x, expected +0x%x"
            % (target_offset, EXPECTED_THREADS_MINUS_1_OFFSET),
            file=sys.stderr,
        )
        return 1

    print(
        "musl_libc_abi_test OK (__libc size 0x%x, threads_minus_1 offset 0x%x)"
        % (EXPECTED_LIBC_SIZE, target_offset)
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
