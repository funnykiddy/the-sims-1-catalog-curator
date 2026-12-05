"""Independently check the three legacy IFF fixture outputs.

Usage: python verify_legacy.py FIXTURE_FOLDER VERIFY_LEGACY_OUTPUT_FOLDER
Requires Pillow. Reads fixtures and disposable C++ test outputs; writes nothing.
"""

from pathlib import Path
from PIL import Image
import hashlib
import io
import json
import struct
import sys

fixtures, outputs = map(Path, sys.argv[1:3])
baseline = json.loads(Path(__file__).with_name("legacy_render_sha256.json").read_text())


def chunks(data):
    assert len(data) >= 64 and data[:12] == b"IFF FILE 2.5"
    result, p = [], 64
    while len(data) - p >= 76:
        size = struct.unpack_from(">I", data, p + 4)[0]
        assert 76 <= size <= len(data) - p
        result.append((p, data[p : p + 76], data[p + 76 : p + size]))
        p += size
    tail = data[p:]
    assert tail in (b"", b"\xa3")
    return result, tail


def regular(data):
    return [(h, b) for _, h, b in chunks(data)[0] if h[:4] != b"rsmp"]


def key(header):
    return header[:4], struct.unpack_from(">H", header, 8)[0]


def label(header):
    return header[12:].split(b"\0", 1)[0]


def catalog(header):
    return header[:4] == b"BMP_" and label(header).lower() == b"catalog"


def same_header(old, new):
    assert old[:4] + old[8:] == new[:4] + new[8:]


def check_map(data):
    entries, _ = chunks(data)
    active = {key(h): (p, h) for p, h, _ in entries if h[:4] not in (b"XXXX", b"rsmp")}
    maps = [(p, h, b) for p, h, b in entries if h[:4] == b"rsmp"]
    assert len(maps) == 1
    offset, _, body = maps[0]
    assert struct.unpack_from(">I", data, 60)[0] == offset
    reserved, version, magic, size, types = struct.unpack_from("<II4sII", body)
    assert reserved == version == 0 and magic == b"pmsr" and size == len(body) + 76
    p, seen = 20, set()
    for _ in range(types):
        kind = body[p : p + 4][::-1]
        count = struct.unpack_from("<I", body, p + 4)[0]
        assert kind not in (b"XXXX", b"rsmp")
        p += 8
        for _ in range(count):
            start, identifier, flags = struct.unpack_from("<IHH", body, p)
            p += 8
            end = body.index(b"\0", p)
            name, p = body[p:end], end + 1
            p += p % 2
            k = kind, identifier
            assert k not in seen
            seen.add(k)
            actual_start, header = active[k]
            assert start == actual_start and flags == struct.unpack_from(">H", header, 10)[0]
            assert name == label(header)
    assert p == len(body) and seen == active.keys()


def string_table(data):
    fmt, count = struct.unpack_from("<hH", data)
    assert -3 <= fmt <= 0
    p, records = 4, []

    def text():
        nonlocal p
        if fmt == 0:
            size, p = data[p], p + 1
            value, p = data[p : p + size], p + size
            return value
        end = data.index(b"\0", p)
        value, p = data[p:end], end + 1
        return value

    for _ in range(count):
        language = 1
        if fmt == -3:
            language, p = data[p], p + 1
        value = text()
        comment = text() if fmt <= -2 else b""
        records.append((language, value, comment))
    return fmt, records, data[p:]


for name in ("jack", "SmallWoodTable1", "ShotGun1"):
    original = (fixtures / (name + ".iff")).read_bytes()
    assert hashlib.sha256(original).hexdigest() == baseline["inputs"][name]
    before = regular(original)
    thumbnail = (outputs / (name + "-thumbnail.iff")).read_bytes()
    after = regular(thumbnail)
    assert len(before) == len(after) and chunks(original)[1] == chunks(thumbnail)[1]
    assert original[:60] == thumbnail[:60]
    changed = 0
    for (h, b), (nh, nb) in zip(before, after):
        if catalog(h):
            same_header(h, nh)
            image = Image.open(io.BytesIO(nb))
            image.load()
            assert image.size == (74, 37) and image.mode == "RGB"
            assert b != nb
            changed += 1
        else:
            assert (h, b) == (nh, nb), (name, key(h))
    assert changed == (1 if name == "ShotGun1" else 2)
    check_map(thumbnail)
    for suffix in (b"x", b"xx"):
        edited = (outputs / (name + "-edited-" + suffix.decode() + ".iff")).read_bytes()
        updated = regular(edited)
        assert len(before) == len(updated) and chunks(original)[1] == chunks(edited)[1]
        assert original[:60] == edited[:60]
        objd = next(b for h, b in before if h[:4] == b"OBJD")
        strings = struct.unpack_from("<H", objd, 82)[0]
        for (h, b), (nh, nb) in zip(before, updated):
            same_header(h, nh)
            if h[:4] == b"OBJD":
                assert len(b) == len(nb)
                assert all(b[i] == nb[i] for i in range(len(b)) if i not in (36, 37, 78, 79))
                for offset in (36, 78):
                    assert struct.unpack_from("<H", nb, offset)[0] == (
                        struct.unpack_from("<H", b, offset)[0] ^ 1
                    )
            elif key(h) == (b"CTSS", strings):
                fmt, records, tail = string_table(b)
                next_fmt, next_records, next_tail = string_table(nb)
                assert (fmt, tail) == (next_fmt, next_tail) and len(records) == len(next_records)
                languages = [r[0] or 1 for r in records]
                language = 1 if 1 in languages else languages[0]
                description = [i for i, value in enumerate(languages) if value == language][1]
                for i, (old, new) in enumerate(zip(records, next_records)):
                    expected = (old[0], old[1] + suffix, old[2]) if i == description else old
                    assert new == expected
            else:
                assert (h, b) == (nh, nb), (name, key(h))
        check_map(edited)
    for view, digest in baseline["state_zero_views"][name].items():
        zoom, direction = view.split(":")
        image = outputs / f"{name}-s0-z{zoom}-d{direction}.bmp"
        assert hashlib.sha256(image.read_bytes()).hexdigest() == digest, image.name
    print(
        f"PASS: {name}: independent ordered-resource, XXXX, trailer, catalog/text/flag and resource-map checks; all 12 default-state view hashes match the pre-change renderer"
    )
