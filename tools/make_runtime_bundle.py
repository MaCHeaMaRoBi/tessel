#!/usr/bin/env python3
"""Build the flat runtime bundle packed into the Tessel .pkg.

Bundle format (little-endian):
  8-byte magic b"TESSELB1"
  repeated entries: u32 path_len, u64 size, path bytes (UTF-8 relative), data bytes
Paths are relative to /data/tessel and must use forward slashes without "..".
Usage: tools/make_runtime_bundle.py --jre <jre25-dir> --jdkpatch <jdkpatch-dir> --out <bundle>
"""
import argparse, os, struct, sys

def add_tree(out, base, prefix):
    count = 0
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames.sort(); filenames.sort()
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            if not os.path.isfile(full) or os.path.islink(full):
                continue
            rel = os.path.relpath(full, base).replace(os.sep, '/')
            arc = prefix.rstrip('/') + '/' + rel
            data = open(full, 'rb').read()
            pb = arc.encode('utf-8')
            out.write(struct.pack('<IQ', len(pb), len(data)))
            out.write(pb)
            out.write(data)
            count += 1
    return count

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--jre', required=True)
    ap.add_argument('--jdkpatch', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    with open(a.out, 'wb') as out:
        out.write(b'TESSELB1')
        n = add_tree(out, a.jre, 'jre/25')
        n += add_tree(out, a.jdkpatch, 'jdkpatch')
    print(f'wrote {a.out}: {n} files, {os.path.getsize(a.out)} bytes')

if __name__ == '__main__':
    main()
