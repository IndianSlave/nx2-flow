"""FSR 1's two programs (easu.comp, rcas.comp) compiled for a Switch game's NVN, into ../runtime/fsr_code.h.

  UAM=<uam.exe> python build.py        (and devkitPro's aarch64-none-elf-cpp)

uam: 3ds-nx's (github.com/Olmectron/3ds-nx, third_party/uam) built for compute programs, not devkitPro's 2022 one: that one pairs
instructions in a way that gave wrong results on the console (2026-12-06).

uam compiles for deko3d, whose driver keeps the storage buffers' addresses at 0x140 of constant buffer 0 for a compute program; NVN
keeps them at 0x310. Every place of a program that reads one is found by compiling it twice, with the buffers bound elsewhere the
second time: what differs is an address of that table, and it is moved. NVN's control record is written by the loader (fsr.c): here
are the code and the few numbers it needs. The header is kept in the repository, so that building the loader needs no uam.
"""
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
DKP = os.environ.get('DEVKITPRO_WIN', 'C:/devkitPro')
UAM, CPP = os.environ.get('UAM', ''), DKP + '/devkitA64/bin/aarch64-none-elf-cpp.exe'
if not UAM:
    sys.exit('UAM: which uam.exe?')
DEKO, NVN = 0x140, 0x310


def compile_(name, first, tmp):
    """The program with its three buffers at `first`, `first` + 1 and `first` + 2: (code, its dksh header)."""
    text = open(os.path.join(HERE, name + '.comp')).read().replace('#version 460\n', '')
    flags = ['-D%s_BUFFER=%d' % (n, first + k) for k, n in enumerate(('IN', 'OUT', 'CON'))]
    # (cpp says an error at AMD's #extension line for half floats, of a branch that isn't taken, and goes on)
    body = subprocess.run([CPP, '-P', '-undef', '-nostdinc', '-I', os.path.join(HERE, '../third_party/fsr1')] + flags + ['-'],
                          input=text, capture_output=True, text=True).stdout
    base = os.path.join(tmp, '%s%d' % (name, first))
    open(base + '.glsl', 'w').write('#version 460\n' + body)
    r = subprocess.run([UAM, '-s', 'frag', '-o', base + '.dksh', base + '.glsl'], capture_output=True, text=True)
    if not os.path.exists(base + '.dksh'):
        sys.exit('%s: %s%s' % (name, r.stdout, r.stderr))
    d = open(base + '.dksh', 'rb').read()
    _, _, code_at, code_size = struct.unpack_from('<4I', d, 0)
    return d[code_at:code_at + code_size], struct.unpack_from('<16I', d, 24)


def moved(a, b, by):
    """Code `a` with the table's addresses moved; `b` is the same program with its buffers `by` bytes further in the table."""
    assert len(a) == len(b)
    out, n = bytearray(a), 0
    for o in range(0, len(a), 8):
        x, y = struct.unpack_from('<Q', a, o)[0], struct.unpack_from('<Q', b, o)[0]
        if x == y:
            continue
        if x >> 52 == 0xEF9:  # ldc: an offset in bytes
            shift, unit, bits, bank = 20, 1, 16, x >> 36 & 31
        else:  # an operand c[bank][offset]: in words
            assert x >> 56 in (0x4C, 0x4B, 0x49), hex(x)
            shift, unit, bits, bank = 20, 4, 14, x >> 34 & 31
        mask = (1 << bits) - 1
        was, other = (x >> shift & mask) * unit, (y >> shift & mask) * unit
        assert bank == 0 and other - was == by and DEKO <= was < DEKO + 48 and x & ~(mask << shift) == y & ~(mask << shift), hex(x)
        struct.pack_into('<Q', out, o, x & ~(mask << shift) | (was - DEKO + NVN) // unit << shift)
        n += 1
    assert n
    return bytes(out), n


with tempfile.TemporaryDirectory() as tmp, open(os.path.join(HERE, '../runtime/fsr_code.h'), 'w', newline='\n') as out:
    out.write('// Made by ../fsr/build.py from easu.comp and rcas.comp: AMD\'s FidelityFX Super Resolution 1.2.0 (MIT,\n'
              '// ../third_party/fsr1), Maxwell code. Not to be changed by hand.\n')
    for name in ('easu', 'rcas'):
        (a, h), (b, _) = compile_(name, 0, tmp), compile_(name, 4, tmp)
        code, n = moved(a, b, 0x40)
        typ, entry, gprs, c1off, c1size, scratch, bx, by, bz, shared, lpos, lneg, crs, barriers = h[:14]
        assert typ == 5 and entry == 0 and not c1size and not shared and not lpos and not lneg and not barriers, h
        # (uam asks for a call stack whatever the program does; the loader gives none: there must be no jump, call or early return,
        # only the exit and uam's jump to itself after it)
        for o in range(0, len(code), 8):
            x = struct.unpack_from('<Q', code, o)[0]
            assert o % 32 == 0 or x >> 56 not in (0xE2, 0xE3) or x >> 52 == 0xE30 or x >> 52 == 0xE24 and x >> 20 & 0xFFFFFF in (0xFFFFF0, 0xFFFFF8), 'a jump at %x: %x' % (o, x)
        words = struct.unpack('<%dI' % (len(code) // 4), code)
        out.write('#define FSR_%s_GPRS %d\nstatic const u32 fsr_%s[%d] = {\n' % (name.upper(), gprs, name, len(words)))
        for k in range(0, len(words), 8):
            out.write('    ' + ', '.join('0x%08x' % w for w in words[k:k + 8]) + ',\n')
        out.write('};\n')
        print(name, len(code), 'bytes,', gprs, 'registers,', n, 'addresses moved')
