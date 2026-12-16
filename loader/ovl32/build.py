"""ovl32's build: the 32-bit module that gives a 32-bit game nx2-flow's in-game overlay (ovl32.c), as an NSO.

  python loader/ovl32/build.py      ->  loader/ovl32/out/ovl32.nso (and ovl32.elf)

Needs devkitARM (arm-none-eabi-gcc), whose compiler makes the ARMv7 code a 32-bit Switch process runs (A32). The NSO is written
here from the ELF's three segments, uncompressed and without hashes (the loaders check them only when the header says so).
The settings block ("OVL32CFG", ovl32.c) is in the NSO's data as it is: its place in the file is said at the end.
"""
import hashlib
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'out')
DKP = next((d for d in (os.environ.get('DEVKITPRO', ''), 'C:/devkitPro', '/opt/devkitpro') if d and os.path.isdir(d)), 'C:/devkitPro')
GCC = os.path.join(DKP, 'devkitARM', 'bin', 'arm-none-eabi-gcc')
FLAGS = ['-march=armv7-a', '-marm', '-mfloat-abi=softfp', '-mfpu=vfpv3-d16', '-fno-math-errno', '-fno-tree-loop-distribute-patterns', '-O2', '-fPIC', '-fvisibility=hidden', '-ffreestanding',
         '-fno-stack-protector', '-fno-asynchronous-unwind-tables', '-fno-unwind-tables', '-fno-exceptions', '-Wall', '-Wextra',
         '-Wno-unused-parameter']
SOURCES = ['crt0.S', 'svc.S', 'ovl32.c']


def run(cmd):
    r = subprocess.run(cmd, cwd=HERE)
    if r.returncode:
        sys.exit(f'failed: {" ".join(cmd)}')


def elf_segments(path):
    data = open(path, 'rb').read()
    assert data[:4] == b'\x7fELF' and data[4] == 1, 'not a 32-bit ELF'
    phoff, = struct.unpack_from('<I', data, 0x1C)
    phentsize, phnum = struct.unpack_from('<HH', data, 0x2A)
    loads = []
    for k in range(phnum):
        p_type, p_offset, p_vaddr, _, p_filesz, p_memsz, p_flags, _ = struct.unpack_from('<IIIIIIII', data, phoff + k * phentsize)
        if p_type == 1:
            loads.append((p_vaddr, data[p_offset:p_offset + p_filesz], p_memsz, p_flags))
    assert len(loads) == 3 and [f for *_, f in loads] == [5, 4, 6], f'expected code, read-only, data segments: {loads}'
    return loads


def section_range(path, name):
    data = open(path, 'rb').read()
    shoff, = struct.unpack_from('<I', data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', data, 0x2E)
    sh = [struct.unpack_from('<IIIIIIIIII', data, shoff + k * shentsize) for k in range(shnum)]
    strtab = sh[shstrndx]
    for s in sh:
        n = data[strtab[4] + s[0]:data.index(b'\0', strtab[4] + s[0])].decode()
        if n == name:
            return s[3], s[5]  # address, size
    return 0, 0


def write_nso(elf, out):
    (t_at, text, _, _), (r_at, ro, _, _), (d_at, rw, d_mem, _) = elf_segments(elf)
    bss = d_mem - len(rw)
    head = bytearray(0x100)
    struct.pack_into('<4sIII', head, 0, b'NSO0', 0, 0, 0)  # (flags 0: nothing compressed, no hash checked)
    off = 0x100
    struct.pack_into('<IIII', head, 0x10, off, t_at, len(text), 0)
    struct.pack_into('<IIII', head, 0x20, off + len(text), r_at, len(ro), 0)
    struct.pack_into('<IIII', head, 0x30, off + len(text) + len(ro), d_at, len(rw), bss)
    build_id = hashlib.sha256(text + ro + rw).digest()[:0x20]
    head[0x40:0x60] = build_id
    struct.pack_into('<III', head, 0x60, len(text), len(ro), len(rw))
    dynstr, dynstr_n = section_range(elf, '.dynstr')
    dynsym, dynsym_n = section_range(elf, '.dynsym')
    struct.pack_into('<IIIIII', head, 0x88, 0, 0, dynstr - r_at, dynstr_n, dynsym - r_at, dynsym_n)
    for k, seg in enumerate((text, ro, rw)):
        head[0xA0 + 0x20 * k:0xC0 + 0x20 * k] = hashlib.sha256(seg).digest()
    open(out, 'wb').write(bytes(head) + text + ro + rw)
    return build_id


def main():
    os.makedirs(OUT, exist_ok=True)
    objs = []
    for s in SOURCES:
        o = os.path.join(OUT, os.path.splitext(s)[0] + '.o')
        run([GCC] + FLAGS + ['-c', s, '-o', o])
        objs.append(o)
    elf = os.path.join(OUT, 'ovl32.elf')
    run([GCC] + FLAGS + ['-shared', '-nostdlib', '-Wl,--hash-style=sysv', '-Wl,-T,ovl32.ld', '-Wl,--no-undefined',
                         '-Wl,-z,max-page-size=0x1000', '-Wl,-init,ovl32_init', '-Wl,-Bsymbolic', '-Wl,--build-id=none', '-o', elf] + objs + ['-lgcc'])
    nso = os.path.join(OUT, 'ovl32.nso')
    bid = write_nso(elf, nso)
    data = open(nso, 'rb').read()
    at = data.find(b'OVL32CFG')
    assert at > 0 and data.find(b'OVL32CFG', at + 1) < 0, 'the settings block'
    print(f'{nso}: {os.path.getsize(nso)} bytes, build id {bid[:8].hex()}, settings block at 0x{at:x}')


if __name__ == '__main__':
    main()
