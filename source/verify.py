"""Renderer regression checks using user-supplied fixtures, never editing them.

Usage: python verify.py /path/to/native/renderer /path/to/fixtures
The fixtures are bb_aircraftpainting1.iff and bb_aircraftpainting2.iff.
Requires Pillow. PE validation is performed separately using pefile.
"""

from pathlib import Path
from PIL import Image
import hashlib, io, os, random, struct, subprocess, sys, tempfile

renderer = Path(sys.argv[1]).resolve()
fixtures = Path(sys.argv[2]).resolve()
files = [fixtures / f"bb_aircraftpainting{i}.iff" for i in (1, 2)]
original = [p.read_bytes() for p in files]


def unpack(data):
    p = 64
    out = []
    while p < len(data):
        size = struct.unpack_from(">I", data, p + 4)[0]
        out.append((data[p : p + 76], data[p + 76 : p + size]))
        p += size
    assert p == len(data)
    return out


def pack(chunks):
    data = bytearray(original[0][:64])
    data[60:64] = b"\0" * 4
    for header, body in chunks:
        h = bytearray(header)
        struct.pack_into(">I", h, 4, 76 + len(body))
        data += h + body
    return data


def catalog(data):
    for h, b in unpack(data):
        if h[:4] == b"BMP_" and struct.unpack_from(">H", h, 8)[0] == 2000:
            return b
    raise AssertionError("Catalog image missing")


assert catalog(original[0]) == catalog(original[1]), "Expected matching inherited catalog images"
env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
with tempfile.TemporaryDirectory(prefix="simcat_verify_") as temp:
    root = Path(temp)

    def run(data, expected=True):
        src = root / "input.iff"
        out = root / "preview.bmp"
        src.write_bytes(data)
        if out.exists():
            out.unlink()
        r = subprocess.run(
            [str(renderer), str(src), str(out), "300"], capture_output=True, env=env, timeout=15
        )
        assert b"AddressSanitizer" not in r.stderr and b"runtime error:" not in r.stderr, (
            r.stderr.decode(errors="replace")
        )
        if expected:
            assert r.returncode == 0, r.stderr.decode(errors="replace")
            im = Image.open(out)
            assert im.size == (300, 300)
            return out.read_bytes()
        assert r.returncode == 1, r.stderr.decode(errors="replace")
        assert not out.exists(), "Unsupported resources must not create a misleading preview"

    rendered = [run(data) for data in original]
    assert rendered[0] != rendered[1], "Fresh aircraft previews must be distinct"
    print("PASS: identical inherited thumbnails produce distinct fresh aircraft previews")
    # Both supported SPR2 container versions must render the same pixels.
    converted = []
    for h, b in unpack(original[0]):
        if h[:4] == b"SPR2":
            version, count, pal = struct.unpack_from("<III", b)
            assert version == 1000
            offsets = list(struct.unpack_from("<" + "I" * count, b, 12)) + [len(b)]
            body = bytearray(struct.pack("<III", 1001, pal, count))
            for i in range(count):
                frame = bytearray(b[offsets[i] : offsets[i + 1]])
                struct.pack_into("<H", frame, 8, pal)
                body += struct.pack("<II", 1001, len(frame)) + frame
            b = body
        converted.append((h, b))
    assert run(pack(converted)) == rendered[0]
    print("PASS: SPR2 v1000 and v1001 render identically")
    # DGRP 20003 omits X/Y object offsets; these fixtures use zero offsets.
    converted = []
    for h, b in unpack(original[0]):
        if h[:4] == b"DGRP":
            version, count = struct.unpack_from("<HI", b)
            assert version == 20004
            out = bytearray(struct.pack("<HI", 20003, count))
            p = 6
            for _ in range(count):
                d, z, n = struct.unpack_from("<III", b, p)
                out += b[p : p + 12]
                p += 12
                for _ in range(n):
                    assert b[p + 24 : p + 32] == b"\0" * 8
                    out += b[p : p + 24]
                    p += 32
            b = out
        converted.append((h, b))
    assert run(pack(converted)) == rendered[0]
    print("PASS: DGRP 20003 and 20004 render identically for zero-offset fixtures")
    # Missing palettes, dynamic sprites, and malformed files must fail cleanly.
    run(pack([(h, b) for h, b in unpack(original[0]) if h[:4] != b"PALT"]), False)
    visible_sprite = min(
        struct.unpack_from(">H", h, 8)[0] for h, b in unpack(original[0]) if h[:4] == b"SPR2"
    )
    modified = []
    for h, b in unpack(original[0]):
        if h[:4] == b"OBJD" and struct.unpack_from("<h", b, 22)[0] >= 0:
            b = bytearray(b)
            struct.pack_into("<HH", b, 128, visible_sprite, 1)
        modified.append((h, b))
    run(pack(modified), False)
    for data in (b"", b"not an IFF file", original[0][:100], original[0][:-1]):
        run(data, False)
    corrupted = bytearray(original[0])
    struct.pack_into(">I", corrupted, 68, 0xFFFFFFFF)
    run(corrupted, False)
    print("PASS: missing palettes, dynamic sprites and truncated/malformed files fail cleanly")
    # Deterministic fuzzing of sprite payloads exercises packet validation under ASan/UBSan.
    rng = random.Random(20261203)
    basechunks = unpack(original[0])
    for _ in range(40):
        mutated = []
        for h, b in basechunks:
            if h[:4] == b"SPR2":
                b = bytearray(b)
                for _ in range(6):
                    b[rng.randrange(len(b))] ^= rng.randrange(1, 256)
            mutated.append((h, b))
        src = root / "fuzz.iff"
        dst = root / "fuzz.bmp"
        src.write_bytes(pack(mutated))
        r = subprocess.run(
            [str(renderer), str(src), str(dst), "37"], capture_output=True, env=env, timeout=15
        )
        assert r.returncode in (0, 1), r.stderr.decode(errors="replace")
        assert b"AddressSanitizer" not in r.stderr and b"runtime error:" not in r.stderr, (
            r.stderr.decode(errors="replace")
        )
    print("PASS: 40 deterministic sprite mutations complete without sanitizer errors")
assert [p.read_bytes() for p in files] == original, "Fixture bytes must remain unchanged"
print("PASS: input object files remain byte-for-byte unchanged")
for p in files:
    print(p.name, hashlib.sha256(p.read_bytes()).hexdigest())
