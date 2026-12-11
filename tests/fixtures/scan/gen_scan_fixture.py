"""Writes the synthetic scripts and archive the scanner tests use (no game data).

python3 tests/fixtures/scan/gen_scan_fixture.py   (from the repository root)

gap/scripts/gl_fixture_gap.int   - calls set_selectable_perk (0x81BD, not implemented) and names the
                                   metarule add_trait (not implemented) for sfall_func1.
gap/mods/override.dat            - DAT2 archive with a script of the same name that also calls
                                   set_selectable_perk (folder mode lists both copies).
gap/mods/mods_order.txt          - lists override.dat and missing.dat (absent on purpose).
gap/ddraw.ini                    - AlwaysReloadMsgs=1 (missing), SingleCore=1 (Windows
                                   only), TimeLimit=13 (sfall's default), AllowDShowSound=1.
gap/sound/music/                 - 01hub.wma (Fallout 2 Dualscreen can't play it), 02mstrlr.mp3 and
                                   03wrldmp.wav (it can): only the wma is a gap under
                                   AllowDShowSound.
clean/scripts/gl_fixture_clean.int - vanilla opcodes and read_int at a supported address
                                   (0x59E96C, the inventory's bag depth).
dynhook/scripts/gl_fixture_dynhook.int - register_hook_proc with a hook id computed at run time.
broken/mods/broken.dat           - DAT2 archive whose script is garbage.

Layout as src/interpreter.cc reads it: 42 bytes of code, the procedure table at 42, the
identifiers, a 0xFFFFFFFF marker, the static strings, a 0xFFFFFFFF marker, then the code.
"""
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
PUSH = 0xC001
STRING = 0x9001


def entry(text):
    raw = text.encode('ascii') + b'\0'
    if len(raw) % 2:
        raw += b'\0'
    return struct.pack('>H', len(raw)) + raw


def script(strings, code_ops):
    header = b''.join(struct.pack('>Hi', PUSH, 0) for _ in range(7))  # 42 bytes of pushes
    procedures = struct.pack('>i', 1) + struct.pack('>6i', 0, 0, 0, 0, 0, 0)
    identifiers = entry('start')
    table = b''.join(entry(s) for s in strings)
    out = header + procedures
    out += struct.pack('>i', len(identifiers)) + identifiers + struct.pack('>I', 0xFFFFFFFF)
    out += struct.pack('>i', len(table)) + table + struct.pack('>I', 0xFFFFFFFF)
    for op, arg in code_ops:
        out += struct.pack('>H', op)
        if arg is not None:
            out += struct.pack('>i', arg)
    return out


def dat2(files):
    data = b''
    tree = struct.pack('<I', len(files))
    for name, blob in files:
        offset = len(data)
        data += blob
        raw = name.encode('ascii')
        tree += struct.pack('<I', len(raw)) + raw + struct.pack('<BIII', 0, len(blob), len(blob), offset)
    total = len(data) + len(tree) + 8
    return data + tree + struct.pack('<II', len(tree), total)


def write(path, blob):
    path = os.path.join(HERE, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(blob)


vanilla = [(PUSH, 1), (PUSH, 2), (PUSH, 0x59E96C), (0x8158, None)]
gap = script(['add_trait'], [(PUSH, 1), (0x81BD, None), (STRING, 2), (PUSH, 0), (0x8277, None)])

write('gap/scripts/gl_fixture_gap.int', gap)
write('gap/mods/override.dat', dat2([('scripts\\gl_fixture_gap.int', script([], [(PUSH, 1), (0x81BD, None)]))]))
write('gap/mods/mods_order.txt', b'override.dat\r\nmissing.dat\r\n')
# A setting Fallout 2 Dualscreen lacks, a Windows-only one and one at sfall's default.
write('gap/ddraw.ini', b'[Misc]\r\nAlwaysReloadMsgs=1\r\nSingleCore=1\r\nTimeLimit=13\r\n[Sound]\r\nAllowDShowSound=1\r\n')
# Music sfall plays in place of the ACMs; only the name and extension matter.
write('gap/sound/music/01hub.wma', b'\x30\x26\xb2\x75')
write('gap/sound/music/02mstrlr.mp3', b'ID3')
write('gap/sound/music/03wrldmp.wav', b'RIFF')
write('clean/scripts/gl_fixture_clean.int', script([], vanilla))
write('clean/scripts/gl_fake_perks.int', script(['Fixture'], [
    (STRING, 2), (PUSH, 1), (PUSH, 0), (STRING, 2), (0x81BC, None),
    (PUSH, 155), (0x81C1, None), (STRING, 2), (0x81C1, None),
]))
# register_hook_proc(1 + 2, proc 0): the hook id isn't a literal.
write('dynhook/scripts/gl_fixture_dynhook.int', script([], [(PUSH, 1), (PUSH, 2), (0x8039, None), (PUSH, 0), (0x8262, None)]))
write('broken/mods/broken.dat', dat2([('scripts\\gl_fixture_broken.int', b'\x00\x01' * 40)]))

# A DAT whose entry count cannot fit in the directory table.
write('malformed/mods/truncated.dat', struct.pack('<III', 0x7fffffff, 4, 12))
write('standalone/scripts/hs_fixture.int', script([], vanilla))
write('unsafe/scripts/gl_fixture_offset.int', script([], [
    (PUSH, 0x470650), (PUSH, -1), (PUSH, 2), (0x81D4, None),
]))
write('unsafe/ddraw.ini', b'[Debugging]\r\nAllowUnsafeScripting=1\r\n')
