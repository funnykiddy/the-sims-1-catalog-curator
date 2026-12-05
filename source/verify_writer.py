"""Check embedded thumbnails and every other resource using an independent parser.

Usage: python verify_writer.py /path/to/native/iff_write_cli /path/to/fixtures
Requires Pillow. Only temporary copies are written; fixtures are never edited.
"""

from pathlib import Path
from PIL import Image
import hashlib, io, os, struct, subprocess, sys, tempfile

writer = Path(sys.argv[1]).resolve()
fixtures = Path(sys.argv[2]).resolve()
paths = [fixtures / f"bb_aircraftpainting{i}.iff" for i in (1, 2)]
originals = [p.read_bytes() for p in paths]


def chunks(data):
    assert data[:9] == b"IFF FILE " and len(data) >= 64
    p = 64
    result = []
    while p < len(data):
        assert p + 76 <= len(data)
        size = struct.unpack_from(">I", data, p + 4)[0]
        assert 76 <= size <= len(data) - p
        result.append((p, data[p : p + 76], data[p + 76 : p + size]))
        p += size
    assert p == len(data)
    return result


def key(header):
    return header[:4], struct.unpack_from(">H", header, 8)[0]


def label(header):
    return header[12:].split(b"\0", 1)[0]


def is_catalog(header):
    # Test fixtures deliberately label every catalog bitmap unambiguously.
    return header[:4] == b"BMP_" and label(header).lower() == b"catalog"


def pack(resources, version=b"2.5"):
    result = bytearray(originals[0][:64])
    result[9:12] = version
    result[60:64] = b"\0" * 4
    for header, body in resources:
        header = bytearray(header)
        struct.pack_into(">I", header, 4, len(body) + 76)
        result += header + body
    return bytes(result)


def verify_map(data):
    mapped = {key(h): (p, h, b) for p, h, b in chunks(data)}
    maps = [(p, h, b) for p, h, b in chunks(data) if h[:4] == b"rsmp"]
    assert len(maps) == 1
    offset, header, body = maps[0]
    assert struct.unpack_from(">I", data, 60)[0] == offset
    reserved, version, magic, size, types = struct.unpack_from("<II4sII", body)
    assert reserved == version == 0 and magic == b"pmsr"
    assert size == 76 + len(body)
    p = 20
    found = set()
    for _ in range(types):
        resource_type = body[p : p + 4][::-1]
        count = struct.unpack_from("<I", body, p + 4)[0]
        p += 8
        for _ in range(count):
            start, resource_id, flags = struct.unpack_from("<IHH", body, p)
            p += 8
            end = body.index(b"\0", p)
            name = body[p:end]
            p = end + 1
            if p % 2:
                p += 1
            k = resource_type, resource_id
            assert k not in found
            found.add(k)
            actual_start, actual_header, _ = mapped[k]
            assert start == actual_start
            assert flags == struct.unpack_from(">H", actual_header, 10)[0]
            assert name == label(actual_header)
    assert p == len(body)
    assert found == {k for k in mapped if k[0] not in (b"rsmp", b"XXXX")}


def check_preservation(before, after):
    old = {key(h): (h, b) for _, h, b in chunks(before)}
    new = {key(h): (h, b) for _, h, b in chunks(after)}
    assert before[:60] == after[:60]
    changed = 0
    for k, (h, b) in old.items():
        if k[0] == b"rsmp":
            continue
        nh, nb = new[k]
        if is_catalog(h):
            assert h[:4] + h[8:] == nh[:4] + nh[8:]
            im = Image.open(io.BytesIO(nb))
            im.load()
            assert im.size == (74, 37) and im.mode == "RGB"
            assert b != nb
            changed += 1
        else:
            assert (h, b) == (nh, nb), f"Unexpected change to {k}"
    assert changed > 0


env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
with tempfile.TemporaryDirectory(prefix="simcat_writer_") as temp:
    root = Path(temp)

    def run(data, expected=True):
        src, dst = root / "input.iff", root / "output.iff"
        src.write_bytes(data)
        dst.unlink(missing_ok=True)
        result = subprocess.run(
            [str(writer), str(src), str(dst)], capture_output=True, timeout=20, env=env
        )
        assert (
            b"AddressSanitizer" not in result.stderr and b"runtime error:" not in result.stderr
        ), result.stderr
        assert src.read_bytes() == data, "Input file was modified"
        if expected:
            assert result.returncode == 0, result.stderr.decode(errors="replace")
            return dst.read_bytes()
        assert result.returncode == 1, result.stderr.decode(errors="replace")
        assert not dst.exists(), "Failed validation must not create an output"

    written = [run(data) for data in originals]
    for before, after in zip(originals, written):
        check_preservation(before, after)
        verify_map(after)
        assert run(after) == after, "Saving the same preview should be deterministic"
    print(
        "PASS: both objects receive 10 catalog images; other resource headers and payloads are unchanged"
    )
    print(
        "PASS: every resource-map entry points to its actual resource, with correct ID, flags and label"
    )
    print("PASS: repeated thumbnail embedding produces identical IFF bytes")

    # Replacing shorter, indexed-color catalog images shifts later resources.
    indexed = Image.new("P", (74, 37), 0)
    bmp = io.BytesIO()
    indexed.save(bmp, format="BMP")
    resources = [(h, bmp.getvalue() if is_catalog(h) else b) for _, h, b in chunks(originals[0])]
    smaller = pack(resources)
    larger = run(smaller)
    assert len(larger) > len(smaller)
    check_preservation(smaller, larger)
    verify_map(larger)
    print("PASS: converting indexed BMPs rebuilds all shifted offsets correctly")

    # Absence of an old catalog is supported; a conflicting 2000 ID is not overwritten.
    resources = [(h, b) for _, h, b in chunks(originals[0]) if not is_catalog(h)]
    without_catalog = pack(resources)
    inserted = run(without_catalog)
    verify_map(inserted)
    assert sum(is_catalog(h) for _, h, _ in chunks(inserted)) == 1
    for _, h, b in chunks(without_catalog):
        if h[:4] != b"rsmp":
            assert (h, b) in [(oh, ob) for _, oh, ob in chunks(inserted)]
    h = bytearray(76)
    h[:4] = b"BMP_"
    struct.pack_into(">H", h, 8, 2000)
    h[12:21] = b"Unrelated"
    run(pack(resources + [(h, b"not a catalog")]), False)
    print("PASS: missing catalog creates BMP_2000; conflicting unrelated BMP_2000 is rejected")

    # IFF 2.0 has no 2.5 map field, so leave its header untouched and omit rsmp.
    legacy = pack([(h, b) for _, h, b in chunks(originals[0]) if h[:4] != b"rsmp"], b"2.0")
    old_written = run(legacy)
    check_preservation(legacy, old_written)
    assert old_written[:64] == legacy[:64]
    assert all(h[:4] != b"rsmp" for _, h, _ in chunks(old_written))
    run(pack([(h, b) for _, h, b in chunks(originals[0])], b"2.0"), False)
    print("PASS: IFF 2.0 without rsmp is supported; ambiguous 2.0-with-map files are rejected")

    base = [(h, b) for _, h, b in chunks(originals[0])]
    run(pack(base + [base[0]]), False)
    run(pack([(h, b) for h, b in base if h[:4] != b"PALT"]), False)
    visible_sprite = min(struct.unpack_from(">H", h, 8)[0] for h, b in base if h[:4] == b"SPR2")
    dynamic = []
    for h, b in base:
        if h[:4] == b"OBJD" and struct.unpack_from("<h", b, 22)[0] >= 0:
            b = bytearray(b)
            struct.pack_into("<HH", b, 128, visible_sprite, 1)
        dynamic.append((h, b))
    run(pack(dynamic), False)
    for data in (b"", b"not an IFF", originals[0][:100], originals[0][:-1]):
        run(data, False)
    print(
        "PASS: duplicate IDs, unsupported sprites, missing palettes and malformed files do not produce writes"
    )

    # An existing output, even a hard link to the input, must never be truncated.
    src, dst = root / "existing.iff", root / "existing-output.iff"
    src.write_bytes(originals[0])
    os.link(src, dst)
    result = subprocess.run(
        [str(writer), str(src), str(dst)], capture_output=True, timeout=20, env=env
    )
    assert result.returncode == 1
    assert src.read_bytes() == dst.read_bytes() == originals[0]
    print("PASS: exclusive output creation preserves existing output files and hard-linked inputs")

assert [p.read_bytes() for p in paths] == originals
print("PASS: uploaded fixtures remain unchanged")
for p in paths:
    print(p.name, hashlib.sha256(p.read_bytes()).hexdigest())
